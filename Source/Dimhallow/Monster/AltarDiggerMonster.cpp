#include "Monster/AltarDiggerMonster.h"
#include "Dimhallow.h"
#include "DimhallowCharacter.h"
#include "Animation/AnimSequence.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/DamageEvents.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Interaction/RitualAltarActor.h"
#include "Monster/SmokePuffActor.h"
#include "Net/UnrealNetwork.h"
#include "PhysicsEngine/BodyInstance.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

AAltarDiggerMonster::AAltarDiggerMonster()
{
	// 키 35cm짜리 작은 몸. 눈높이도 낮춰야 시야와 공격 판정이 몸에서 나갑니다
	SetBaseCapsuleSize(18.0f, 18.0f);
	BaseEyeHeight = 12.0f;
	GetCharacterMovement()->MaxStepHeight = 30.0f;

	static ConstructorHelpers::FObjectFinder<USkeletalMesh> BodyMesh(TEXT("/Game/Monster/AltarDigger/SK_AltarDigger.SK_AltarDigger"));
	if (BodyMesh.Succeeded())
	{
		// the mesh faces +Y, so turn it to face forward
		GetMesh()->SetSkeletalMeshAsset(BodyMesh.Object);
		GetMesh()->SetRelativeLocationAndRotation(FVector(0.0f, 0.0f, -18.0f), FRotator(0.0f, -90.0f, 0.0f));
	}
	static ConstructorHelpers::FObjectFinder<UAnimSequence> RunAnim(TEXT("/Game/Monster/AltarDigger/A_AltarDigger_Run.A_AltarDigger_Run"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> CrawlAnim(TEXT("/Game/Monster/AltarDigger/A_AltarDigger_Crawl.A_AltarDigger_Crawl"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> IdleAnim(TEXT("/Game/Monster/AltarDigger/A_AltarDigger_Idle.A_AltarDigger_Idle"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> AttackAnim(TEXT("/Game/Monster/AltarDigger/A_AltarDigger_Attack.A_AltarDigger_Attack"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> EmergeAnim(TEXT("/Game/Monster/AltarDigger/A_AltarDigger_Emerge.A_AltarDigger_Emerge"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> BurrowAnim(TEXT("/Game/Monster/AltarDigger/A_AltarDigger_Burrow.A_AltarDigger_Burrow"));
	if (RunAnim.Succeeded()) MoveAnimation = RunAnim.Object;
	if (CrawlAnim.Succeeded()) WalkAnimation = CrawlAnim.Object;
	if (IdleAnim.Succeeded()) IdleAnimation = IdleAnim.Object;
	if (AttackAnim.Succeeded()) AttackAnimation = AttackAnim.Object;
	if (EmergeAnim.Succeeded()) EmergeAnimation = EmergeAnim.Object;
	if (BurrowAnim.Succeeded()) BurrowAnimation = BurrowAnim.Object;

	VanishSmokeClass = ASmokePuffActor::StaticClass();

	// 사람 뼈대가 아니라서 자세 보정 없이 만든 동작 그대로 씁니다
	bPlayClipsAsMade = true;
	bIdleWhenStoppedHunting = true;
	AnimationBlendTime = 0.12f;
	// 발이 미끄러지지 않는 속도(동작을 만들 때 잰 값)
	MoveAnimationSpeed = 163.0f;
	WalkAnimationSpeed = 45.0f;
	MoveAnimationMinSpeed = 8.0f;
	WanderSpeed = 60.0f;
	WanderRadius = 400.0f;
	ChaseSpeed = 320.0f;

	// 몸을 일으켜 두 손으로 내리찍습니다. 온몸으로 하는 동작이고 13번째 프레임에 손이 땅에 닿습니다
	bFullBodyAttackAnimation = true;
	AttackAnimationRate = 1.0f;
	AttackAnimationHitTime = 13.0f / 30.0f;
	AttackWindup = 13.0f / 30.0f;
	AttackResumeDelay = 0.9f;
	AttackCooldown = 1.4f;
	AttackStartRange = 80.0f;
	AttackHitRadius = 80.0f;
	AttackDamage = 10.0f;

	SightRange = 1500.0f;
	SightHalfAngle = 180.0f;

	// 무엇에 맞든 한 방에 죽습니다
	MaxHealth = 1.0f;
	bSwingBackWhenHit = false;
	// 날아가야 하므로 막 힘이 빠진 몸의 속도를 누르지 않습니다
	RagdollSettleTime = 0.0f;
	RagdollMaxSettleSpeed = 3000.0f;
	// 팔 수 있는 시체로 할지는 아직 정하지 않았습니다
	CorpseValue = 0;

	// 큰 괴물의 발소리는 이 몸에 맞지 않습니다
	FootstepSounds.Empty();
}

void AAltarDiggerMonster::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AAltarDiggerMonster, Phase);
	DOREPLIFETIME(AAltarDiggerMonster, LaunchVelocity);
}

void AAltarDiggerMonster::BeginPlay()
{
	Super::BeginPlay();
	// 이미 나와 있는 괴물이 뒤늦게 보이게 된 컴퓨터에서는 나오는 동작을 다시 하지 않습니다
	PhaseStartTime = GetWorld()->GetTimeSeconds();
	SetTouchable(Phase == EAltarDiggerPhase::Out);
	ShowPhase();
}

void AAltarDiggerMonster::ShowPhase()
{
	// 안 보이는 몸은 자세가 갱신되지 않아, 나오는 첫 순간에 서 있는 모습이 번쩍 보입니다. 다 나올 때까지는 안 보여도 갱신합니다
	GetMesh()->VisibilityBasedAnimTickOption = Phase == EAltarDiggerPhase::Out
		? GetDefault<AAltarDiggerMonster>(GetClass())->GetMesh()->VisibilityBasedAnimTickOption : EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	GetMesh()->SetVisibility(Phase != EAltarDiggerPhase::Buried);
}

void AAltarDiggerMonster::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (bDead) return;
	const float Since = GetWorld()->GetTimeSeconds() - PhaseStartTime;
	const bool bWanted = Phase == EAltarDiggerPhase::Out || (Phase == EAltarDiggerPhase::Emerging && Since >= EmergeHittableTime)
		|| (Phase == EAltarDiggerPhase::Burrowing && Since < BurrowHittableTime);
	if (bWanted != bTouchable) SetTouchable(bWanted);
	// 조종기가 붙으면서 걷기로 되돌아가면 충돌이 꺼진 채 바닥 밑으로 떨어지므로 계속 붙잡아 둡니다
	// 동작은 반복 재생되므로 처음(서 있는 자세)으로 돌아가기 직전에 숨깁니다. 이때 몸은 이미 땅 밑에 있습니다
	if (Phase == EAltarDiggerPhase::Burrowing && (!BurrowAnimation || Since >= BurrowAnimation->GetPlayLength() - 0.1f)) GetMesh()->SetVisibility(false);
	if (!bTouchable && HasAuthority() && GetCharacterMovement()->MovementMode != MOVE_None) GetCharacterMovement()->DisableMovement();
}

void AAltarDiggerMonster::SetTouchable(bool bNewTouchable)
{
	bTouchable = bNewTouchable;
	GetCapsuleComponent()->SetCollisionEnabled(bTouchable ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
	if (!HasAuthority()) return;
	if (bTouchable) GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	else GetCharacterMovement()->DisableMovement();
}

void AAltarDiggerMonster::SetPhase(EAltarDiggerPhase NewPhase)
{
	if (!HasAuthority() || Phase == NewPhase) return;
	Phase = NewPhase;
	OnRep_Phase();
	ForceNetUpdate();
}

void AAltarDiggerMonster::OnRep_Phase()
{
	PhaseStartTime = GetWorld()->GetTimeSeconds();
	ShowPhase();
}

void AAltarDiggerMonster::Emerge()
{
	if (bDead || Phase != EAltarDiggerPhase::Buried) return;
	UE_LOG(LogDimhallow, Log, TEXT("[AltarDigger][Server] %s digs its way out"), *GetName());
	SetPhase(EAltarDiggerPhase::Emerging);
}

void AAltarDiggerMonster::Burrow()
{
	if (!HasAuthority() || bDead || Phase != EAltarDiggerPhase::Out) return;
	UE_LOG(LogDimhallow, Log, TEXT("[AltarDigger][Server] %s digs back into the ground"), *GetName());
	// 하던 공격은 그만두고 그 자리에서 파고듭니다
	CancelAttack();
	StopMove();
	Prey = nullptr;
	ClearDebugTarget();
	SetState(EMonsterState::Wander);
	SetPhase(EAltarDiggerPhase::Burrowing);
	// 클라이언트의 동작이 조금 늦게 끝나도 잘리지 않게 여유를 둡니다
	RemoveAfter((BurrowAnimation ? BurrowAnimation->GetPlayLength() : 0.0f) + 0.5f);
}

void AAltarDiggerMonster::RemoveAfter(float Delay)
{
	GetWorldTimerManager().SetTimer(RemoveTimer, FTimerDelegate::CreateWeakLambda(this, [this]() { Destroy(); }), FMath::Max(Delay, 0.1f), false);
}

void AAltarDiggerMonster::OnDied()
{
	Super::OnDied();
	// 파고들던 중에 죽었어도 날아간 몸이 도중에 없어지지 않게 시간을 새로 잽니다
	// 연기 속에서 몸이 가려진 뒤에 없앱니다. 클라이언트가 조금 늦어도 연기가 먼저 나오게 여유를 둡니다
	RemoveAfter(CorpseVanishTime + VanishHideDelay + 0.5f);
}

void AAltarDiggerMonster::Vanish()
{
	// 날아간 몸은 액터 자리에 없고 컴퓨터마다 떨어진 곳도 달라서, 이 컴퓨터에 보이는 몸 가운데에서 피웁니다
	if (VanishSmokeClass && GetNetMode() != NM_DedicatedServer)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		GetWorld()->SpawnActor<ASmokePuffActor>(VanishSmokeClass, GetMesh()->Bounds.Origin, FRotator::ZeroRotator, Params);
	}
	GetWorldTimerManager().SetTimer(VanishTimer, FTimerDelegate::CreateWeakLambda(this, [this]() { GetMesh()->SetVisibility(false, true); }), VanishHideDelay, false);
}

ARitualAltarActor* AAltarDiggerMonster::FindAltar()
{
	// 제단 모듈이 괴물보다 늦게 불려 올 수 있어, 찾을 때까지 다시 봅니다
	if (Altar.IsValid()) return Altar.Get();
	float Closest = FMath::Square(AltarRange);
	for (TActorIterator<ARitualAltarActor> It(GetWorld()); It; ++It)
	{
		const float Distance = FVector::DistSquared(It->GetActorLocation(), GetActorLocation());
		if (Distance > Closest) continue;
		Closest = Distance;
		Altar = *It;
	}
	return Altar.Get();
}

UAnimSequence* AAltarDiggerMonster::GetPostureAnimation(float& OutPlayRate) const
{
	if (Phase == EAltarDiggerPhase::Burrowing)
	{
		OutPlayRate = 1.0f;
		return BurrowAnimation;
	}
	if (Phase == EAltarDiggerPhase::Out || !EmergeAnimation) return nullptr;
	const float Since = GetWorld()->GetTimeSeconds() - PhaseStartTime;
	// 동작은 반복 재생되므로 처음(땅속)으로 돌아가기 직전에 대기 동작으로 넘깁니다
	if (Phase == EAltarDiggerPhase::Emerging && Since >= EmergeAnimation->GetPlayLength() - 0.05f) return nullptr;
	OutPlayRate = Phase == EAltarDiggerPhase::Buried ? 0.0f : 1.0f;
	return EmergeAnimation;
}

void AAltarDiggerMonster::UpdateState()
{
	if (Phase == EAltarDiggerPhase::Burrowing) return;
	const float Now = GetWorld()->GetTimeSeconds();
	const ARitualAltarActor* NearAltar = FindAltar();
	if (Phase == EAltarDiggerPhase::Buried)
	{
		if (NearAltar)
		{
			// 의식이 이미 끝난 제단에서는 나오지 않습니다. 한 번 시작했으면 도중에 손을 떼도 나옵니다
			if (NearAltar->IsDone()) return;
			if (EmergeTime < 0.0f && NearAltar->IsChanting()) EmergeTime = Now + FMath::FRandRange(0.0f, MaxEmergeDelay);
			if (EmergeTime >= 0.0f && Now >= EmergeTime) Emerge();
			return;
		}
		for (TActorIterator<ADimhallowCharacter> It(GetWorld()); It; ++It)
			if (It->CanPlay() && FVector::Dist(It->GetActorLocation(), GetActorLocation()) <= EmergeDistance)
			{
				Emerge();
				break;
			}
		return;
	}
	if (Phase == EAltarDiggerPhase::Emerging)
	{
		if (EmergeAnimation && Now - PhaseStartTime < EmergeAnimation->GetPlayLength()) return;
		SetPhase(EAltarDiggerPhase::Out);
	}
	if (NearAltar && NearAltar->IsDone())
	{
		Burrow();
		return;
	}
	if (IsAttacking()) return;

	// 보이는 사람 중 가장 가까운 사람을 쫓고, 안 보이게 되어도 잠깐은 쫓던 사람을 기억합니다
	TArray<APawn*> Visible;
	GetVisiblePlayers(Visible);
	float Closest = TNumericLimits<float>::Max();
	for (APawn* Player : Visible)
	{
		const float Distance = FVector::DistSquared(Player->GetActorLocation(), GetActorLocation());
		if (Distance >= Closest) continue;
		Closest = Distance;
		Prey = Player;
		PreySeenTime = Now;
	}
	const ADimhallowCharacter* Target = Cast<ADimhallowCharacter>(Prey.Get());
	if (!Target || !Target->CanPlay() || Now - PreySeenTime > LoseSightTime)
	{
		Prey = nullptr;
		ClearDebugTarget();
		SetState(EMonsterState::Wander);
		TickWander();
		return;
	}

	const FVector Goal = Target->GetActorLocation();
	SetDebugTarget(Goal);
	if (FVector::Dist2D(GetActorLocation(), Goal) > AttackStartRange)
	{
		SetState(EMonsterState::Chase);
		MoveToward(Goal, ChaseSpeed, AttackStartRange * 0.6f);
		return;
	}
	if (Now >= NextAttackTime)
	{
		NextAttackTime = Now + AttackCooldown;
		StartAttack(Goal);
		return;
	}
	// 다음 공격까지는 바로 앞에서 노려봅니다
	SetState(EMonsterState::Chase);
	StopMove();
	const FVector Towards = (Goal - GetActorLocation()).GetSafeNormal2D();
	if (!Towards.IsNearlyZero()) SetActorRotation(FRotator(0.0f, Towards.Rotation().Yaw, 0.0f));
}

float AAltarDiggerMonster::TakeDamage(float Damage, const FDamageEvent& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	// 아직 땅속에 있으면 맞지 않습니다. 그때 죽으면 물리 몸이 바닥 밑에서 시작해 빠져 버립니다
	if (!HasAuthority() || bDead || !bTouchable || Damage <= 0.0f || Cast<AMonsterBase>(DamageCauser)) return 0.0f;
	// 때린 사람 반대쪽으로 날아갑니다. 바로 위에서 내려쳐도 멀리 날아가게 조준 방향이 아니라 서 있던 자리로 정합니다
	const AActor* Striker = EventInstigator && EventInstigator->GetPawn() ? EventInstigator->GetPawn() : DamageCauser;
	FVector Away = Striker ? (GetActorLocation() - Striker->GetActorLocation()).GetSafeNormal2D() : FVector::ZeroVector;
	if (Away.IsNearlyZero()) Away = -GetActorForwardVector().GetSafeNormal2D();
	LaunchVelocity = Away * LaunchSpeed + FVector::UpVector * LaunchLift;
	return Super::TakeDamage(Damage, DamageEvent, EventInstigator, DamageCauser);
}

void AAltarDiggerMonster::OnWentLimp()
{
	GetWorldTimerManager().SetTimer(VanishTimer, this, &AAltarDiggerMonster::Vanish, CorpseVanishTime, false);
	// 이미 죽어 있던 몸이 나중에 보이게 된 컴퓨터에서는 다시 날리지 않습니다
	const FVector Launch = LaunchVelocity;
	// 땅에 반쯤 묻힌 채 맞았으면 몸을 바닥 위로 뽑아 올립니다. 그대로 두면 묻힌 뼈가 바닥 밑으로 빠져 버립니다
	if (Phase == EAltarDiggerPhase::Emerging || Phase == EAltarDiggerPhase::Burrowing)
	{
		const float Floor = GetActorLocation().Z - GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		float Lowest = Floor;
		for (const FBodyInstance* Part : GetMesh()->Bodies)
			if (Part && Part->IsInstanceSimulatingPhysics()) Lowest = FMath::Min(Lowest, float(Part->GetBodyBounds().Min.Z));
		for (FBodyInstance* Part : GetMesh()->Bodies)
		{
			if (Lowest >= Floor || !Part || !Part->IsInstanceSimulatingPhysics()) continue;
			FTransform Where = Part->GetUnrealWorldTransform();
			Where.AddToTranslation(FVector(0.0f, 0.0f, Floor - Lowest + 1.0f));
			Part->SetBodyTransform(Where, ETeleportType::TeleportPhysics);
		}
	}
	if (Launch.IsNearlyZero() || GetWorld()->GetTimeSeconds() - CreationTime < 1.0f) return;
	// 정해진 동작처럼 보이지 않게, 구르는 방향과 팔다리가 휘둘리는 방향을 맞을 때마다 새로 고릅니다. 나머지는 물리에 맡깁니다
	FVector Centre = FVector::ZeroVector;
	float Mass = 0.0f;
	for (const FBodyInstance* Part : GetMesh()->Bodies)
	{
		if (!Part || !Part->IsInstanceSimulatingPhysics()) continue;
		Centre += Part->GetCOMPosition() * Part->GetBodyMass();
		Mass += Part->GetBodyMass();
	}
	if (Mass <= 0.0f) return;
	Centre /= Mass;
	const FVector Tumble = FMath::VRand() * FMath::DegreesToRadians(LaunchTumble * FMath::FRandRange(0.4f, 1.0f));
	for (FBodyInstance* Part : GetMesh()->Bodies)
	{
		if (!Part || !Part->IsInstanceSimulatingPhysics()) continue;
		// 팔다리가 가늘고 빨라서 얇은 바닥이나 벽을 뚫지 않게 합니다
		Part->SetUseCCD(true);
		const FName Bone = GetMesh()->GetBoneName(Part->InstanceBoneIndex);
		const bool bTorso = Bone == TEXT("pelvis") || Bone == TEXT("spine_01") || Bone == TEXT("spine_02");
		const FVector Flail = bTorso ? FVector::ZeroVector : FMath::VRand() * LaunchFlail;
		Part->SetLinearVelocity(Launch + FVector::CrossProduct(Tumble, Part->GetCOMPosition() - Centre) + Flail, false);
		Part->SetAngularVelocityInRadians(Tumble, false);
	}
}
