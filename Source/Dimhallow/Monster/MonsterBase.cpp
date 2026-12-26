#include "Monster/MonsterBase.h"
#include "Items/MonsterDropItem.h"
#include "Dimhallow.h"
#include "Match/SubMission.h"
#include "NavigationInvokerComponent.h"
#include "Components/PointLightComponent.h"
#include "DimhallowCharacter.h"
#include "FearComponent.h"
#include "Match/RoundState.h"
#include "Monster/HealthComponent.h"
#include "Monster/LightSourceComponent.h"
#include "Monster/LightSourceSubsystem.h"
#include "Monster/MonsterSafeZone.h"
#include "Interaction/DoorActor.h"
#include "LandscapeHeightfieldCollisionComponent.h"
#include "Items/ItemBase.h"
#include "Items/ValuableItem.h"
#include "Shop/RoomBank.h"
#include "AIController.h"
#include "NavigationSystem.h"
#include "Navigation/PathFollowingComponent.h"
#include "Animation/AnimSequence.h"
#include "TwoBoneIK.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/DamageType.h"
#include "GameFramework/PlayerController.h"
#include "Engine/DamageEvents.h"
#include "Engine/OverlapResult.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Components/BoxComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/Engine.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"
#include "DrawDebugHelpers.h"
#include "TimerManager.h"
#include "Monster/SoundSourceSubsystem.h"
#include "Sound/SoundAttenuation.h"
#include "Components/AudioComponent.h"
#include "Sound/SoundBase.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "EngineUtils.h"

namespace
{
	/** Moves every bone below Bone the same way Bone moved, from Before to where it is now in Pose */
	void CarryChildren(const FReferenceSkeleton& Skeleton, TArray<FTransform>& Pose, int32 Bone, const FTransform& Before)
	{
		const FTransform Move = Before.Inverse() * Pose[Bone];

		// parents always come before their children
		for (int32 Child = Bone + 1; Child < Pose.Num() && Child < Skeleton.GetNum(); ++Child)
		{
			for (int32 Parent = Skeleton.GetParentIndex(Child); Parent != INDEX_NONE; Parent = Skeleton.GetParentIndex(Parent))
			{
				if (Parent == Bone)
				{
					Pose[Child] = Pose[Child] * Move;
					break;
				}
			}
		}
	}

	/** Turns a bone about its own root and carries everything below it along */
	void TurnBone(const FReferenceSkeleton& Skeleton, TArray<FTransform>& Pose, int32 Bone, const FQuat& Turn)
	{
		const FTransform Before = Pose[Bone];
		Pose[Bone].SetRotation((Turn * Before.GetRotation()).GetNormalized());
		CarryChildren(Skeleton, Pose, Bone, Before);
	}

	/** Reference pose of a bone in component space */
	FTransform RefComponentTransform(const FReferenceSkeleton& Skeleton, int32 Bone)
	{
		FTransform Result = FTransform::Identity;

		for (; Bone != INDEX_NONE; Bone = Skeleton.GetParentIndex(Bone))
		{
			Result = Result * Skeleton.GetRefBonePose()[Bone];
		}

		return Result;
	}
}

AMonsterBase::AMonsterBase()
{
	PrimaryActorTick.bCanEverTick = true;

	// 엔진 기본값(초당 100번)이면 호스트가 매 프레임 괴물마다 바뀐 값을 비교합니다. 위치는 클라이언트가 부드럽게 이어 주고,
	// 공격·처형처럼 바로 보여야 하는 변화는 ForceNetUpdate로 즉시 보내므로 초당 30번이면 충분합니다
	SetNetUpdateFrequency(30.0f);

	// 괴물 주변 35m만 실행 중에 내비메시를 만들고, 50m 밖으로 멀어지면 지웁니다.
	// 열두 마리가 한꺼번에 넓게 만들면 생성 직후 타일 생성이 몰려 프레임이 크게 떨어집니다. 시야(20m)와 배회 범위에는 이걸로 충분하고,
	// 더 먼 목표는 가는 동안 앞쪽이 차례로 만들어집니다
	NavInvoker = CreateDefaultSubobject<UNavigationInvokerComponent>(TEXT("NavInvoker"));
	NavInvoker->SetGenerationRadii(3500.0f, 5000.0f);

	// let a plain AI controller drive placed and spawned monsters
	AIControllerClass = AAIController::StaticClass();
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;

	// turn towards the direction of travel
	bUseControllerRotationYaw = false;
	GetCharacterMovement()->bOrientRotationToMovement = true;
	GetCharacterMovement()->RotationRate = FRotator(0.0f, 540.0f, 0.0f);

	// steer round other monsters rather than pushing into them and stopping dead
	GetCharacterMovement()->bUseRVOAvoidance = true;
	GetCharacterMovement()->AvoidanceConsiderationRadius = 300.0f;

	BaseCapsuleRadius = GetCapsuleComponent()->GetUnscaledCapsuleRadius();
	BaseCapsuleHalfHeight = GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight();

	// a hidden copy of the body plays the swing; its upper body is laid onto the real one
	SwingPoseMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("SwingPoseMesh"));
	// on the capsule, not the body: the body waits for this one to tick, and a child of the body would have to wait for the body
	SwingPoseMesh->SetupAttachment(GetCapsuleComponent());
	SwingPoseMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SwingPoseMesh->SetHiddenInGame(true);
	SwingPoseMesh->SetCastShadow(false);
	SwingPoseMesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;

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

	// the light monsters' own steps; others replace them with theirs or clear them
	MoveSound = nullptr;
	for (int32 Index = 1; Index <= 10; ++Index)
	{
		const FString Path = FString::Printf(TEXT("/Game/Audio/Monster/Common/MonsterStep_%02d.MonsterStep_%02d"), Index, Index);
		ConstructorHelpers::FObjectFinder<USoundBase> Step(*Path);
		if (Step.Succeeded()) FootstepSounds.Add(Step.Object);
	}
}

void AMonsterBase::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AMonsterBase, State);
	DOREPLIFETIME(AMonsterBase, AttackCount);
	DOREPLIFETIME(AMonsterBase, HitReactCount);
	DOREPLIFETIME(AMonsterBase, ExecuteVictim);
	DOREPLIFETIME(AMonsterBase, AlertLocation);
	DOREPLIFETIME(AMonsterBase, bHasDebugTarget);
	DOREPLIFETIME(AMonsterBase, DebugTargetLocation);
	DOREPLIFETIME(AMonsterBase, SqueezeSize);
	DOREPLIFETIME(AMonsterBase, HitPoints);
	DOREPLIFETIME(AMonsterBase, bDead);
	DOREPLIFETIME(AMonsterBase, DragPuller);
	DOREPLIFETIME(AMonsterBase, DragHelpers);
	DOREPLIFETIME(AMonsterBase, DragBone);
	DOREPLIFETIME(AMonsterBase, CorpseAnchor);
	DOREPLIFETIME(AMonsterBase, bCorpseSold);
}

void AMonsterBase::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	// grow the capsule with the body and keep the feet on its bottom
	const float HalfHeight = BaseCapsuleHalfHeight * BodyScale;
	GetCapsuleComponent()->SetCapsuleSize(BaseCapsuleRadius * BodyScale, HalfHeight);
	GetMesh()->SetRelativeScale3D(FVector(BodyScale));
	GetMesh()->SetRelativeLocation(FVector(0.0f, 0.0f, -HalfHeight));
	PlaceholderMesh->SetRelativeScale3D(FVector(BaseCapsuleRadius / 50.0f, BaseCapsuleRadius / 50.0f, BaseCapsuleHalfHeight / 50.0f) * BodyScale);

	PlaceholderMesh->SetVisibility(!HasAnimatedBody());
}

void AMonsterBase::BeginPlay()
{
	Super::BeginPlay();
	if (HasAuthority()) HitPoints = MaxHealth;
	// 바닥 데칼이 바닥 가까이 있는 몸(기절해 쓰러진 사슴, 바닥에 붙은 가면 등)에 바닥 무늬로 찍히지 않게 합니다
	TInlineComponentArray<UPrimitiveComponent*> Parts(this);
	for (UPrimitiveComponent* Part : Parts) Part->SetReceivesDecals(false);

	// every machine animates the body itself, driven by the replicated movement
	if (HasAnimatedBody())
	{
		PlayingAnimation = MoveAnimation;
		GetMesh()->PlayAnimation(MoveAnimation, true);
		GetMesh()->SetPlayRate(0.0f);

		// the body reads the swing copy's pose; a frame behind at worst, which doesn't show
		SwingPoseMesh->SetSkeletalMeshAsset(GetMesh()->GetSkeletalMeshAsset());

		// the copy is never drawn, so the engine can drop it to a low LOD whose skeleton leaves bones out.
		// Their pose is then never updated and the swing laid on the body shows nothing (the deer's swing was lost this way).
		// Always work out the full skeleton
		SwingPoseMesh->SetForcedLOD(1);

		// it only has to move while a swing plays; PlayAttackAnimation wakes it
		SwingPoseMesh->SetComponentTickEnabled(false);

		// the eyes on the body's own texture glow while hunting, through the material
		if (bGlowingEyes && GetNetMode() != NM_DedicatedServer)
		{
			EyeMaterial = GetMesh()->CreateDynamicMaterialInstance(0);
			EyeMaterial->SetVectorParameterValue(TEXT("EyeGlowColor"), EyeGlowColor);
			EyeMaterial->SetVectorParameterValue(TEXT("EyeBulbColor"), EyeGlowColor);
			const int32 HeadIndex = GetMesh()->GetBoneIndex(HeadBone);

			if (HeadIndex != INDEX_NONE && EyeLightIntensity > 0.0f)
			{
				const FTransform HeadRest = RefComponentTransform(GetMesh()->GetSkeletalMeshAsset()->GetRefSkeleton(), HeadIndex);
				EyeLight = NewObject<UPointLightComponent>(this);
				EyeLight->SetMobility(EComponentMobility::Movable);
				EyeLight->SetIntensityUnits(ELightUnits::Candelas);
				EyeLight->SetIntensity(0.0f);
				EyeLight->SetAttenuationRadius(EyeLightRadius);
				EyeLight->SetLightColor(EyeGlowColor);
				EyeLight->SetCastShadows(false);
				EyeLight->SetupAttachment(GetMesh(), HeadBone);
				// in front of the eye and a little above it, so it lights what the eye looks at rather than the mouth below
				EyeLight->SetRelativeLocation(HeadRest.InverseTransformPosition(EyeLocation + EyeLightOffset));
				EyeLight->SetVisibility(false);
				EyeLight->RegisterComponent();
			}
		}

		MouthPoseHandle = GetMesh()->RegisterOnBoneTransformsFinalizedDelegate(
			FOnBoneTransformsFinalizedMultiCast::FDelegate::CreateUObject(this, &AMonsterBase::ApplyFacePose));
	}

	// AI only runs on the server
	if (HasAuthority())
	{
		GetCharacterMovement()->MaxWalkSpeed = WanderSpeed;

		// 같이 스폰된 괴물들이 같은 프레임에 몰려서 생각하지 않도록 첫 시작을 흩어 둡니다
		GetWorld()->GetTimerManager().SetTimer(PerceptionTimer, this, &AMonsterBase::UpdateStateIfPlaying, PerceptionInterval, true,
			FMath::FRandRange(0.01f, PerceptionInterval));
	}
}

void AMonsterBase::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	Super::EndPlay(EndPlayReason);

	GetMesh()->UnregisterOnBoneTransformsFinalizedDelegate(MouthPoseHandle);

	// a sound stopped while the monster is torn down must not start again
	if (MoveAudio)
	{
		MoveAudio->OnAudioFinished.RemoveAll(this);
	}

	StopKnocking();
	GetWorld()->GetTimerManager().ClearTimer(PerceptionTimer);
	GetWorld()->GetTimerManager().ClearTimer(AttackTimer);
	GetWorld()->GetTimerManager().ClearTimer(ExecuteBiteSoundTimer);
}

void AMonsterBase::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	// 죽은 몸은 움직임·소리·공격을 모두 멈추고, 넘어지는 중이면 옆으로 눕히기만 합니다
	if (bDead)
	{
		if (TipOverStartTime >= 0.0f)
		{
			const float Alpha = FMath::Clamp((GetWorld()->GetTimeSeconds() - TipOverStartTime) / TipOverTime, 0.0f, 1.0f);
			const float Fall = Alpha * Alpha;
			// 몸의 앞뒤 축(액터 X)을 중심으로 옆으로 넘어갑니다
			GetMesh()->SetRelativeRotation(FQuat(FVector::ForwardVector, FMath::DegreesToRadians(90.0f * Fall)) * TipOverFromRotation);
			if (Alpha >= 1.0f) TipOverStartTime = -1.0f;
		}
		TickCorpse(DeltaTime);
		// 막 무너진 몸은 관절이 한계를 넘은 자세에서 시작하면 용수철처럼 튀어 오르므로, 잠깐 동안 부위마다 속도를 눌러 둡니다
		if (RagdollStartTime >= 0.0f)
		{
			if (GetWorld()->GetTimeSeconds() - RagdollStartTime > RagdollSettleTime) RagdollStartTime = -1.0f;
			else
				for (FBodyInstance* Bone : GetMesh()->Bodies)
				{
					if (!Bone || !Bone->IsInstanceSimulatingPhysics()) continue;
					const FVector Velocity = Bone->GetUnrealWorldVelocity();
					if (Velocity.SizeSquared() > FMath::Square(RagdollMaxSettleSpeed))
						Bone->SetLinearVelocity(Velocity.GetClampedToMaxSize(RagdollMaxSettleSpeed), false);
				}
		}
		return;
	}

	UpdateHitStep();

	// 웅크린 만큼 머리를 낮춥니다. 갑자기 꺾이지 않게 천천히 따라갑니다
	const float DuckTarget = SqueezeSize.IsZero() ? 0.0f : FMath::Max(0.0f, (BaseCapsuleHalfHeight * BodyScale - static_cast<float>(SqueezeSize.Y)) * 2.0f);
	DuckDrop = FMath::FInterpTo(DuckDrop, DuckTarget, DeltaTime, 8.0f);

	{ TRACE_CPUPROFILER_EVENT_SCOPE(MB_MoveAnim); UpdateMoveAnimation(); }
	{ TRACE_CPUPROFILER_EVENT_SCOPE(MB_MoveSound); UpdateMoveSound(); }
	{ TRACE_CPUPROFILER_EVENT_SCOPE(MB_Footsteps); UpdateFootsteps(); }
	{ TRACE_CPUPROFILER_EVENT_SCOPE(MB_Eyes); UpdateEyes(DeltaTime); }
	UpdateExecutionHold();
	{ TRACE_CPUPROFILER_EVENT_SCOPE(MB_Touch); CheckTouchAttack(); }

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
	case EMonsterState::Alert:
		Label = TEXT("Alert");
		Color = FColor::Magenta;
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

	// monsters never hurt each other, and the dead feel nothing
	if (!HasAuthority() || bDead || Damage <= 0.0f || Cast<AMonsterBase>(DamageCauser))
	{
		return ActualDamage;
	}

	HitPoints = FMath::Max(HitPoints - Damage, 0.0f);
	UE_LOG(LogDimhallow, Log, TEXT("[Monster][Server] %s took %.0f damage: %.0f / %.0f"), *GetName(), Damage, HitPoints, MaxHealth);
	if (HitPoints <= 0.0f)
	{
		Die();
		UFearComponent::NotifyMonsterKilled(this, EventInstigator);
		return ActualDamage;
	}

	// 이미 맞아서 멈춰 있는 동안 또 맞으면 체력만 깎입니다. 맞는 모션을 처음부터 다시 하거나 멈춰 있는 시간을 늘리지 않습니다
	if (IsStunned())
	{
		UE_LOG(LogDimhallow, Log, TEXT("[Monster][Server] %s was hit while stunned: no new flinch or stun"), *GetName());
		return ActualDamage;
	}
	// 기절에서 막 깨어난 잠깐 동안은 맞아도 체력만 깎입니다. 계속 때려 영원히 묶어 두지 못하게 합니다. 처형 중이면 그래도 놓아줍니다
	if (IsStunImmune() && !ExecuteVictim)
	{
		UE_LOG(LogDimhallow, Log, TEXT("[Monster][Server] %s was hit just after a stun: immune, no flinch or stun"), *GetName());
		return ActualDamage;
	}

	// 맞으면 잠깐 멈칫하며 쏜 사람 반대쪽으로 밀려납니다(쫓아내지는 않습니다). 멈칫하는 동안은 닿아도 처형하지 않습니다
	// 맞는 모션이 있으면 그 모션이 끝날 때까지 멈춰 있습니다
	// 처형 도중에 맞으면 놓아줍니다. 붙잡혀 있던 사람은 체력을 잃고 풀려나고, 원래 그만큼도 안 남았으면 기절합니다
	// 멈추는 순간(StunFor) 처형이 풀리므로 그 전에 누구였는지 적어 둡니다
	ADimhallowCharacter* Released = Cast<ADimhallowCharacter>(ExecuteVictim);
	// 그냥 배회하던 중에 맞았으면 멈칫이 끝난 뒤 맞은 쪽으로 한 번 휘두르고 다시 배회합니다(쫓아가지는 않음). 쫓던 중이면 그대로 쫓습니다.
	// 되받아 휘두르던 중에 또 맞았으면 다시 되받아칩니다. 멈추면(StunFor) 휘두르기가 취소되므로 그 전에 판단합니다
	const bool bAnswerHit = bSwingBackWhenHit && !Released && (bSwingingBack || CanSwingBack());
	StunHitTime = GetWorld()->GetTimeSeconds();
	StunFor(GetHitReactTime() > 0.0f ? GetHitReactTime() : ShotStunDuration);
	CancelAttack();
	StopMove();
	if (Released && ARoundState::IsPlaying(GetWorld()))
	{
		UE_LOG(LogDimhallow, Log, TEXT("[Execution][Server] %s was hit and let go of %s"), *GetName(), *Released->GetName());
		if (const UHealthComponent* Health = Released->FindComponentByClass<UHealthComponent>())
			// 괴물이 준 피해로 넣으면 한 번에 기절하는 규칙에 걸리므로 주체 없이 그만큼만 깎습니다
			UGameplayStatics::ApplyDamage(Released, Health->GetMaxHealth() * ExecutionBreakDamageRatio, nullptr, nullptr, UDamageType::StaticClass());
	}
	const AActor* Shooter = EventInstigator && EventInstigator->GetPawn() ? EventInstigator->GetPawn() : DamageCauser;
	FVector Away = Shooter ? (GetActorLocation() - Shooter->GetActorLocation()).GetSafeNormal2D() : FVector::ZeroVector;
	if (Away.IsNearlyZero()) Away = -GetActorForwardVector().GetSafeNormal2D();
	if (bAnswerHit)
	{
		// 때린 사람이 그때 서 있던 쪽을 겨눕니다. 휘두를 때 그 사람을 다시 찾지 않습니다
		SwingBackAim = Shooter ? Shooter->GetActorLocation() : GetActorLocation() - Away * 200.0f;
		UE_LOG(LogDimhallow, Log, TEXT("[Monster][Server] %s was hit while calm: swings back once after the flinch"), *GetName());
	}
	const bool bStep = HitReactAnimation && HitStepBack > 0.0f;
	if (Shooter && ShotKnockbackSpeed > 0.0f && !bStep)
	{
		// 맞은 반대쪽으로 밀려납니다. 맞는 모션에 뒷걸음이 있는 괴물은 대신 그 모션에 맞춰 물러납니다(UpdateHitStep)
		LaunchCharacter(Away * ShotKnockbackSpeed + FVector(0.0f, 0.0f, ShotKnockbackSpeed * 0.2f), true, false);
	}
	StartHitReact();
	if (bStep)
	{
		HitStepDirection = Away;
		HitStepped = 0.0f;
	}
	OnHit(Damage, EventInstigator, DamageCauser);
	return ActualDamage;
}

void AMonsterBase::StunFor(float Seconds)
{
	if (!HasAuthority() || bDead) return;
	StunEndTime = FMath::Max(StunEndTime, GetWorld()->GetTimeSeconds() + Seconds);
	CancelAttack();
	StopMove();
}

bool AMonsterBase::TryLongStun(float Seconds)
{
	if (!HasAuthority() || bDead) return false;
	const float Now = GetWorld()->GetTimeSeconds();
	if (IsStunImmune()) return false;
	// 이번 타격이 아니라 그 전에 맞아 멈춰 있던 중이면 늘리지 않습니다
	if (IsStunned() && StunHitTime < Now) return false;
	// 맞는 모션이 있는 괴물은 모션 길이만큼만 멈춥니다
	if (GetHitReactTime() > 0.0f) Seconds = GetHitReactTime();
	StunFor(Seconds);
	UE_LOG(LogDimhallow, Log, TEXT("[Monster][Server] %s stunned for %.1f s"), *GetName(), Seconds);
	return true;
}

void AMonsterBase::Die()
{
	if (!HasAuthority() || bDead) return;
	UE_LOG(LogDimhallow, Log, TEXT("[Monster][Server] %s died"), *GetName());
	USubMission::Notify(this, SubMissionEvents::MonsterKilled, this);
	HitPoints = 0.0f;
	// 붙잡고 있던 사람은 놓아줍니다. 처형 도중이었으면 그 사람은 이미 쓰러진 채로 남습니다
	if (ExecuteVictim) ReleaseExecution();
	OnDied();
	CancelAttack();
	StopMove();
	GetWorld()->GetTimerManager().ClearTimer(PerceptionTimer);
	bDead = true;
	OnRep_Dead();
	ForceNetUpdate();
	SpawnDropItem();
}

void AMonsterBase::SpawnDropItem()
{
	UWorld* World = GetWorld();
	if (!HasAuthority() || !DropItemClass || !World) return;
	// 방장이 로비 모니터에서 시체 끌기를 고른 방에서는 떨구지 않습니다
	if (const ARoomBank* Room = ARoomBank::Get(this); Room && !Room->AreMonsterDropsOn()) return;
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AItemBase* Item = World->SpawnActor<AItemBase>(DropItemClass, GetActorTransform(), Params);
	if (AMonsterDropItem* Drop = Cast<AMonsterDropItem>(Item)) Drop->StartGlow();
	const UStaticMeshComponent* ItemMesh = Item ? Item->GetItemMesh() : nullptr;
	if (!ItemMesh || !ItemMesh->GetStaticMesh())
	{
		if (Item) Item->Destroy();
		return;
	}

	// 아이템은 물리가 없어서 바닥을 직접 찾아 놓습니다. 시체에 파묻히지 않게 몸 둘레부터 찾고, 벽 너머로는 놓지 않습니다
	const FBoxSphereBounds Bounds = ItemMesh->GetStaticMesh()->GetBounds().TransformBy(FTransform(FQuat::Identity, FVector::ZeroVector, ItemMesh->GetRelativeScale3D()));
	const FVector Extent = Bounds.BoxExtent.ComponentMax(FVector(1.0f));
	const FVector Middle = GetActorLocation();
	const float HalfHeight = GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	FCollisionQueryParams Query(SCENE_QUERY_STAT(MonsterDrop), false, this);
	Query.AddIgnoredActor(Item);
	const float Yaw = GetActorRotation().Yaw;
	for (const float Radius : DropItemRadii)
	{
		for (int32 Step = 0; Step < (Radius > 0.0f ? 8 : 1); ++Step)
		{
			const float Angle = FMath::DegreesToRadians(Yaw + 90.0f + Step * 45.0f);
			const FVector Probe = Middle + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.0f) * Radius;
			FHitResult Wall, Floor;
			if (Radius > 0.0f && World->LineTraceSingleByChannel(Wall, Middle, Probe, ECC_Visibility, Query)) continue;
			if (!World->LineTraceSingleByChannel(Floor, Probe, Probe - FVector(0.0f, 0.0f, HalfHeight + 300.0f), ECC_Visibility, Query)) continue;
			if (Floor.ImpactNormal.Z < 0.6f) continue;
			const FQuat Rotation = FQuat::FindBetweenNormals(FVector::UpVector, Floor.ImpactNormal) * FRotator(0.0f, FMath::RandRange(0.0f, 360.0f), 0.0f).Quaternion();
			const FVector Center = Floor.ImpactPoint + Floor.ImpactNormal * (Extent.Z + 1.0f);
			if (Radius > 0.0f && World->OverlapBlockingTestByChannel(Center, Rotation, ECC_Visibility, FCollisionShape::MakeBox(Extent), Query)) continue;
			Item->OnDropped(Center - Rotation.RotateVector(Bounds.Origin), Rotation.Rotator());
			UE_LOG(LogDimhallow, Log, TEXT("[Monster][Server] %s dropped %s"), *GetName(), *GetNameSafe(DropItemClass));
			return;
		}
	}
	// 둘레가 다 막혔으면 죽은 자리 발밑에 둡니다
	Item->OnDropped(Middle - FVector(0.0f, 0.0f, HalfHeight - Extent.Z) - Bounds.Origin, FRotator(0.0f, Yaw, 0.0f));
	UE_LOG(LogDimhallow, Log, TEXT("[Monster][Server] %s dropped %s at its feet"), *GetName(), *GetNameSafe(DropItemClass));
}

void AMonsterBase::OnRep_Dead()
{
	if (!bDead) return;
	// 쓰러진 몸은 길을 막지 않고 바닥에만 남습니다
	GetCharacterMovement()->StopMovementImmediately();
	GetCharacterMovement()->DisableMovement();
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	if (MoveAudio) MoveAudio->Stop();
	// 시체는 쉘터까지 멀리 끌려갈 수 있어서 어디서든 모든 컴퓨터에 보이게 합니다
	if (HasAuthority() && CorpseValue > 0) bAlwaysRelevant = true;
	USkeletalMeshComponent* Body = GetMesh();
	// 쓰러진 몸을 E로 조준할 수 있게 몸 메시가 시야선을 막게 합니다
	if (CorpseValue > 0)
	{
		if (Body->GetCollisionEnabled() == ECollisionEnabled::NoCollision) Body->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		Body->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	}
	if (GetNetMode() == NM_DedicatedServer) return;
	// 죽으면 빛나던 눈이 꺼집니다. 틱이 멈춰 있어서 여기서 바로 끕니다
	EyeAlpha = 0.0f;
	if (EyeMaterial) EyeMaterial->SetScalarParameterValue(TEXT("EyeGlow"), 0.0f);
	if (EyeLight) EyeLight->SetVisibility(false);
	// 쓰러지면서 길게 울부짖습니다. 이미 죽어 있던 시체가 나중에 보이게 된 경우는 조용합니다
	if (GetWorld()->GetTimeSeconds() - CreationTime > 1.0f) PlayMonsterSound(DeathSound, HurtSoundRadius, 1.0f, ExecuteMouthBone);
	if (DeathAnimation && HasAnimatedBody())
	{
		Body->PlayAnimation(DeathAnimation, false);
		return;
	}
	// 죽은 몸에서 대기 동작(숨 쉬듯 부풀었다 가라앉는 움직임)이 계속 돌지 않게 지금 자세에서 멈춥니다
	if (HasAnimatedBody()) Body->Stop();
	DeathStartTime = GetWorld()->GetTimeSeconds();
	// 몸부림치다 쓰러지는 괴물은 그동안 기다렸다가 힘이 빠집니다. 이미 죽어 있던 시체가 나중에 보이게 된 경우는 바로 눕습니다
	if (GetDeathThrashTime() > 0.0f && HasAnimatedBody() && Body->GetPhysicsAsset() && GetWorld()->GetTimeSeconds() - CreationTime > 1.0f)
	{
		GetWorld()->GetTimerManager().SetTimer(DeathRagdollTimer, this, &AMonsterBase::FinishDeathThrash, GetDeathThrashTime(), false);
		return;
	}
	if (StartRagdoll()) return;
	// 죽는 동작도 물리 뼈대도 없는 몸은 굳은 채 옆으로 넘어갑니다
	if (HasAnimatedBody()) Body->Stop();
	TipOverFromRotation = Body->GetRelativeRotation().Quaternion();
	TipOverStartTime = GetWorld()->GetTimeSeconds();
}

bool AMonsterBase::StartRagdoll()
{
	USkeletalMeshComponent* Body = GetMesh();
	if (!HasAnimatedBody() || !Body->GetPhysicsAsset()) return false;
	if (Body->IsSimulatingPhysics()) return true;
	// 힘이 빠져 그 자리에 무너집니다. 캡슐이 남아 있으면 그 안에서 시작한 물리 몸이 밀려 하늘로 튀므로 캡슐 충돌을 끕니다
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	// 지금 자세의 뼈 위치를 먼저 적어 둡니다. 뼈대에 큰 배율이 걸린 몸은 물리 몸이 엉뚱한 자리(발밑)에서 시작하므로 켠 뒤에 이 자리로 옮깁니다
	TArray<FTransform> PoseNow;
	PoseNow.SetNum(Body->GetNumBones());
	for (int32 Index = 0; Index < PoseNow.Num(); ++Index) PoseNow[Index] = Body->GetBoneTransform(Index);
	Body->SetCollisionProfileName(TEXT("Ragdoll"));
	// Ragdoll 프로필은 시야선을 무시해서 E로 조준할 수 없습니다. 팔 수 있는 시체는 시야선을 막습니다
	if (CorpseValue > 0) Body->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	Body->SetAllBodiesSimulatePhysics(true);
	Body->SetSimulatePhysics(true);
	for (FBodyInstance* Bone : Body->Bodies)
	{
		if (!Bone || !PoseNow.IsValidIndex(Bone->InstanceBoneIndex)) continue;
		FTransform Where = PoseNow[Bone->InstanceBoneIndex];
		Where.RemoveScaling();
		Bone->SetBodyTransform(Where, ETeleportType::TeleportPhysics);
		Bone->SetLinearVelocity(FVector::ZeroVector, false);
	}
	// 땅이나 자기 몸에 겹친 채 시작한 뼈가 한꺼번에 밀려나며 공중으로 튀지 않게 빠져나오는 속도를 낮춥니다
	for (FBodyInstance* Bone : Body->Bodies)
		if (Bone) Bone->SetMaxDepenetrationVelocity(RagdollMaxDepenetrationSpeed);
	RagdollStartTime = GetWorld()->GetTimeSeconds();
	// 뼈대에 큰 배율이 걸린 몸(산타·빛 괴물은 145배)은 물리 몸이 지형 높이맵을 뚫고 빠집니다. 상자에는 잘 멈추므로 시체 밑에 보이지 않는 판을 깔아 따라다니게 합니다
	if (Body->Bodies.Num() > 0 && Body->Bodies[0] && Body->Bodies[0]->Scale3D.GetMax() > RagdollFloorMinBoneScale && !CorpseFloor)
	{
		CorpseFloor = NewObject<UBoxComponent>(this, TEXT("CorpseFloor"));
		CorpseFloor->SetUsingAbsoluteLocation(true);
		CorpseFloor->SetUsingAbsoluteRotation(true);
		CorpseFloor->SetBoxExtent(FVector(RagdollFloorHalfSize, RagdollFloorHalfSize, 10.0f));
		CorpseFloor->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		CorpseFloor->SetCollisionObjectType(ECC_WorldStatic);
		CorpseFloor->SetCollisionResponseToAllChannels(ECR_Ignore);
		CorpseFloor->SetCollisionResponseToChannel(ECC_PhysicsBody, ECR_Block);
		CorpseFloor->SetCanEverAffectNavigation(false);
		CorpseFloor->SetHiddenInGame(true);
		CorpseFloor->RegisterComponent();
		UpdateCorpseFloor();

		// 이런 몸은 물리 결과를 뼈대에 옮길 때 배율을 잘못 계산해 몸이 발밑 한 점으로 쪼그라들어 보입니다.
		// 원래 몸은 숨겨 물리만 돌리고, 같은 모델로 만든 보이는 몸의 뼈를 매 프레임 물리 조각 자리에 직접 맞춥니다
		CorpsePose = NewObject<UPoseableMeshComponent>(this, TEXT("CorpsePose"));
		CorpsePose->SetSkinnedAssetAndUpdate(Body->GetSkeletalMeshAsset());
		for (int32 Slot = 0; Slot < Body->GetNumMaterials(); ++Slot) CorpsePose->SetMaterial(Slot, Body->GetMaterial(Slot));
		CorpsePose->SetUsingAbsoluteLocation(true);
		CorpsePose->SetUsingAbsoluteRotation(true);
		CorpsePose->SetUsingAbsoluteScale(true);
		CorpsePose->SetWorldTransform(Body->GetComponentTransform());
		CorpsePose->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		CorpsePose->SetupAttachment(GetRootComponent());
		CorpsePose->RegisterComponent();
		CorpsePoseScale = PoseNow.IsValidIndex(Body->Bodies[0]->InstanceBoneIndex) ? PoseNow[Body->Bodies[0]->InstanceBoneIndex].GetScale3D() : FVector::OneVector;
		// 죽는 순간 자세(손가락 등 물리 조각이 없는 뼈 포함)로 시작합니다
		for (int32 Index = 0; Index < PoseNow.Num(); ++Index)
			CorpsePose->SetBoneTransformByName(Body->GetBoneName(Index), PoseNow[Index], EBoneSpaces::WorldSpace);
		Body->SetVisibility(false, false);
	}
	Body->WakeAllRigidBodies();
	return true;
}

void AMonsterBase::SetState(EMonsterState NewState)
{
	if (State == NewState)
	{
		return;
	}

	State = NewState;

	// each state requests its own moves. Keep the momentum, so a change of mind doesn't stop us dead in the middle of a run
	const FVector Momentum = GetCharacterMovement()->Velocity;
	StopMove();
	GetCharacterMovement()->Velocity = Momentum;

	bWanderMoving = false;
	NextWanderTime = 0.0f;
}

bool AMonsterBase::HasAnimatedBody() const
{
	return MoveAnimation && GetMesh()->GetSkeletalMeshAsset();
}

void AMonsterBase::UpdateMoveSound()
{
	// single footsteps take over from the looped recording when the monster has them
	if (!MoveSound || FootstepSounds.Num() > 0 || GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

	// every machine hears it from the replicated movement, so the sound needs no networking
	const bool bMoving = GetVelocity().SizeSquared2D() >= FMath::Square(MoveSoundMinSpeed);

	if (!MoveAudio)
	{
		if (!bMoving)
		{
			return;
		}

		MoveAudio = USoundSourceSubsystem::CreateAudioComponent(this, MoveSound, MoveSoundRadius);

		if (!MoveAudio)
		{
			return;
		}

		MoveAudio->OnAudioFinished.AddDynamic(this, &AMonsterBase::OnMoveAudioFinished);
		MoveAudio->SetVolumeMultiplier(MoveSoundVolume);
	}

	// a fading sound still counts as playing, so a monster that moves again right away keeps the steps it has
	if (bMoving && !MoveAudio->IsPlaying())
	{
		// start somewhere in the recording so monsters nearby don't step in time with each other
		const float Duration = MoveSound->GetDuration();
		MoveAudio->Play(Duration > 0.0f && Duration < INDEFINITELY_LOOPING_DURATION ? FMath::FRandRange(0.0f, Duration * 0.8f) : 0.0f);
	}
	else if (!bMoving && MoveAudio->IsPlaying())
	{
		MoveAudio->FadeOut(0.3f, 0.0f);
	}
}

void AMonsterBase::OnMoveAudioFinished()
{
	if (MoveAudio && GetVelocity().SizeSquared2D() >= FMath::Square(MoveSoundMinSpeed))
	{
		MoveAudio->Play();
	}
}

void AMonsterBase::UpdateFootsteps()
{
	if (FootstepSounds.Num() == 0 || GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

	// every machine works the steps out from the replicated movement and its own copy of the animation
	const bool bMoving = GetVelocity().SizeSquared2D() >= FMath::Square(MoveSoundMinSpeed) && !ExecuteVictim;
	const float Now = GetWorld()->GetTimeSeconds();
	USkeletalMeshComponent* Body = GetMesh();
	TArray<int32> Bones;

	if (HasAnimatedBody())
	{
		for (const FName& Bone : FootstepBones)
		{
			const int32 Index = Body->GetBoneIndex(Bone);
			if (Index != INDEX_NONE) Bones.Add(Index);
		}
	}

	// no feet to follow: step at a steady pace instead
	if (Bones.Num() == 0)
	{
		if (bMoving && Now - LastFootstepTime >= FootstepFallbackInterval)
		{
			PlayFootstep(NAME_None);
		}
		return;
	}

	FootTracks.SetNum(Bones.Num());

	for (int32 Foot = 0; Foot < Bones.Num(); ++Foot)
	{
		FFootTrack& Track = FootTracks[Foot];
		// height in the body's own frame, so a monster on a wall or a roof steps the same as on the ground
		const float Height = Body->GetBoneTransform(Bones[Foot], FTransform::Identity).GetLocation().Z;

		if (!Track.bStarted)
		{
			Track = FFootTrack();
			Track.Prev = Track.PrevPrev = Track.Low = Track.High = Height;
			Track.bStarted = true;
			continue;
		}

		// the range the foot moves through, forgetting old extremes slowly so a change of gait is picked up.
		// The forgetting is per second, not per frame, so the steps come out the same at any frame rate
		const float Forget = FootstepRangeForgetRate * GetWorld()->GetDeltaSeconds();
		Track.Low = FMath::Min(Track.Low + Forget, Height);
		Track.High = FMath::Max(Track.High - Forget, Height);
		const float Range = Track.High - Track.Low;

		// lifted well clear of the ground since the last step
		if (Height > Track.Low + FMath::Max(FootstepMinLift, Range * 0.4f))
		{
			Track.bLifted = true;
		}

		// it came down to the bottom of its swing on the last frame: that was the foot landing
		const bool bLanded = Track.PrevPrev > Track.Prev && Height >= Track.Prev && Track.Prev <= Track.Low + Range * 0.35f;

		if (bLanded && Track.bLifted && Range >= FootstepMinLift)
		{
			Track.bLifted = false;

			if (bMoving && Now - LastFootstepTime >= FootstepMinGap)
			{
				PlayFootstep(FootstepBones.IsValidIndex(Foot) ? FootstepBones[Foot] : NAME_None);
			}
		}

		Track.PrevPrev = Track.Prev;
		Track.Prev = Height;
	}
}

void AMonsterBase::PlayFootstep(FName Bone)
{
	LastFootstepTime = GetWorld()->GetTimeSeconds();
	UE_LOG(LogDimhallow, Verbose, TEXT("[Footstep] %s"), *GetName());
	USoundBase* Sound = FootstepSounds[FMath::RandRange(0, FootstepSounds.Num() - 1)];
	PlayMonsterSound(Sound, MoveSoundRadius, MoveSoundVolume, Bone, FootstepPitchVariation);
}

void AMonsterBase::PlayMonsterSound(USoundBase* Sound, float Radius, float Volume, FName Bone, float PitchVariation)
{
	if (!Sound || GetNetMode() == NM_DedicatedServer || !GetWorld())
	{
		return;
	}

	USoundAttenuation* Attenuation = NewObject<USoundAttenuation>(GetTransientPackage());
	Attenuation->Attenuation = USoundSourceSubsystem::MakeAttenuation(Radius);
	const FVector Where = Bone != NAME_None && GetMesh()->GetBoneIndex(Bone) != INDEX_NONE ? GetMesh()->GetSocketLocation(Bone)
		: GetActorLocation() - FVector(0.0f, 0.0f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	UGameplayStatics::PlaySoundAtLocation(this, Sound, Where, FRotator::ZeroRotator, Volume, 1.0f + FMath::FRandRange(-PitchVariation, PitchVariation), 0.0f, Attenuation);
}

void AMonsterBase::UpdateMoveAnimation()
{
	if (!HasAnimatedBody())
	{
		return;
	}

	// stand idle when stopped, walk while wandering slowly, run while chasing or moving fast
	const float Speed = GetVelocity().Size2D();
	const bool bCalm = State != EMonsterState::Chase;
	// a body that idles when it stops mid-hunt keeps idling until it is properly moving again, so a stutter doesn't flick between the two
	const bool bHuntIdle = bIdleWhenStoppedHunting && Speed < (bIdling ? MoveAnimationMinSpeed * 3.0f : MoveAnimationMinSpeed);
	const bool bIdle = IdleAnimation && ((bCalm && Speed < MoveAnimationMinSpeed) || bHuntIdle);
	const bool bWalk = WalkAnimation && bCalm && Speed <= WalkMaxSpeed;
	// a flinch takes over the whole body for a moment
	const bool bHitReact = IsHitReacting();
	// a posture such as climbing takes over from everything that follows the speed
	float PostureRate = 1.0f;
	UAnimSequence* Posture = bHitReact ? nullptr : GetPostureAnimation(PostureRate);
	bWalking = (bIdle || bWalk) && !bHitReact && !Posture;
	bIdling = bIdle && !bHitReact && !Posture;
	UAnimSequence* Wanted = bHitReact ? HitReactAnimation.Get() : Posture ? Posture : bIdle ? IdleAnimation.Get() : bWalk ? WalkAnimation.Get() : MoveAnimation.Get();

	// the swing plays out on its own while attacking; walking and running take over again once the attack is done
	// the attack count can arrive a moment before the state does, so a freshly started swing counts even before the state catches up
	bPlayingAttack = ExecuteAnimation && PlayingAnimation == ExecuteAnimation && ExecuteVictim;

	// the swing fades in on the upper body and out again before the clip ends
	if (bSwinging && AttackAnimation)
	{
		const float Start = FMath::Max(AttackAnimationHitTime - AttackWindup * AttackAnimationRate, 0.0f);
		const float Length = (AttackAnimation->GetPlayLength() - Start) / FMath::Max(AttackAnimationRate, KINDA_SMALL_NUMBER);
		const float Since = GetWorld()->GetTimeSeconds() - AttackAnimationStartTime;
		SwingAlpha = FMath::SmoothStep(0.0f, AttackSwingBlendTime, Since) * (1.0f - FMath::SmoothStep(Length - AttackSwingBlendTime * 2.0f, Length, Since));
		bSwinging = Since < Length && !bPlayingAttack;
	}

	if (!bSwinging)
	{
		SwingAlpha = 0.0f;

		// nobody reads the hidden copy until the next swing
		if (SwingPoseMesh->IsComponentTickEnabled())
		{
			SwingPoseMesh->SetComponentTickEnabled(false);
		}
	}

	// a full body attack clip drives the whole body, legs and all, for as long as it plays, but a
	// posture takes the body straight back. The Kidnapper's grab must not keep the legs once the
	// carry it just started runs off, which drags the grab pose across the ground
	const bool bFullBodySwing = bSwinging && AttackAnimation && bFullBodyAttackAnimation && !bPlayingAttack && !Posture;

	if (bFullBodySwing)
	{
		Wanted = AttackAnimation.Get();
		bWalking = false;
		bIdling = false;
	}

	if (bPlayingAttack)
	{
		bWalking = false;
		bIdling = false;
	}
	else if (PlayingAnimation != Wanted || (bHitReact && bRestartHitReact) || (bFullBodySwing && PlayedSwingStartTime != AttackAnimationStartTime))
	{
		bRestartHitReact = false;

		// the new animation fades in from wherever the old one left the body
		BlendFromPose = LastAnimatedPose;
		BlendStartTime = GetWorld()->GetTimeSeconds();
		// 맞을 때는 빨리 움찔하고, 경직에서 원래 동작으로 돌아갈 때는 천천히 섞어 끊기지 않게 합니다
		const bool bIntoHit = HitReactAnimation && Wanted == HitReactAnimation;
		const bool bOutOfHit = HitReactAnimation && PlayingAnimation == HitReactAnimation && !bIntoHit;
		CurrentBlendTime = bIntoHit ? HitReactBlendInTime : bOutOfHit ? HitReactBlendOutTime : AnimationBlendTime;

		PlayingAnimation = Wanted;
		GetMesh()->PlayAnimation(Wanted, true);

		// the swing starts part way in, so the hit lands just as the windup ends
		if (bFullBodySwing)
		{
			PlayedSwingStartTime = AttackAnimationStartTime;
			GetMesh()->SetPosition(FMath::Max(AttackAnimationHitTime - AttackWindup * AttackAnimationRate, 0.0f), false);
		}
	}

	// the alert starts here on every machine: the roar is heard where the monster stands
	if (State != SeenState)
	{
		if (State == EMonsterState::Alert)
		{
			AlertStartTime = GetWorld()->GetTimeSeconds();

			if (AlertSound && GetNetMode() != NM_DedicatedServer)
			{
				USoundAttenuation* Attenuation = NewObject<USoundAttenuation>(GetTransientPackage());
				Attenuation->Attenuation = USoundSourceSubsystem::MakeAttenuation(AlertSoundRadius);
				UGameplayStatics::SpawnSoundAttached(AlertSound, GetMesh(), HeadBone, FVector::ZeroVector, EAttachLocation::SnapToTarget, true,
					AlertSoundVolume, 1.0f, AlertRoarDelay, Attenuation);
			}
		}
		else if (State == EMonsterState::Flee)
		{
			PlayMonsterSound(FleeSound, AlertSoundRadius, AlertSoundVolume, HeadBone);
		}
		else if (State == EMonsterState::Chase && SeenState != EMonsterState::Attack && SeenState != EMonsterState::Alert)
		{
			// a monster that goes straight for a player it spots, without an alert, cries out as it sets off
			PlayMonsterSound(ChaseSound, AlertSoundRadius, AlertSoundVolume, HeadBone);
		}

		SeenState = State;
	}

	// look sharply from one spot to the next while calm, and straight ahead while chasing
	const float LookNow = GetWorld()->GetTimeSeconds();

	if (!bWalking || State == EMonsterState::Alert)
	{
		LookAroundTarget = FVector2D::ZeroVector;
	}
	else if (LookNow >= NextLookAroundTime)
	{
		const float Scale = bIdle ? 1.0f : LookAroundWalkScale;
		LookAroundTarget = FVector2D(FMath::FRandRange(-LookAroundAngle, LookAroundAngle), FMath::FRandRange(-LookAroundPitch, LookAroundPitch)) * Scale;
		NextLookAroundTime = LookNow + FMath::FRandRange(LookAroundIntervalMin, LookAroundIntervalMax);
	}

	LookAround = FMath::Vector2DInterpTo(LookAround, LookAroundTarget, GetWorld()->GetDeltaSeconds(), LookAroundSpeed);

	// the idle keeps its own pace; moves follow the speed and pause on the spot rather than moving in place
	if (bPlayingAttack)
	{
		// PlayAttackAnimation set the rate. In an execution the body holds still from the bite on, rather than straightening back up as the clip does
		if (ExecuteVictim && PlayingAnimation == ExecuteAnimation)
		{
			const float Since = GetWorld()->GetTimeSeconds() - ExecuteStartTime;
			GetMesh()->SetPlayRate(Since >= GetExecuteFreezeTime() ? 0.0f : ExecuteAnimationRate);
		}
	}
	else if (bFullBodySwing)
	{
		GetMesh()->SetPlayRate(AttackAnimationRate);
	}
	else if (bHitReact && bHitReactRewinds)
	{
		// 앞으로 끝까지 갔다가 같은 동작을 거꾸로 되짚어 처음 자세로 돌아옵니다. 다른 동작으로 섞일 때 튀지 않습니다
		const float Since = (GetWorld()->GetTimeSeconds() - HitReactStartTime) / FMath::Max(HitReactDuration, KINDA_SMALL_NUMBER);
		const float Ease = FMath::InterpEaseInOut(0.0f, 1.0f, 1.0f - FMath::Abs(1.0f - 2.0f * FMath::Clamp(Since, 0.0f, 1.0f)), 2.0f);
		GetMesh()->SetPlayRate(0.0f);
		GetMesh()->SetPosition(HitReactRewindDepth * Ease, false);
	}
	else if (bHitReact)
	{
		GetMesh()->SetPlayRate(HitReactRate);
	}
	else if (Posture)
	{
		GetMesh()->SetPlayRate(PostureRate);
	}
	else if (bIdle)
	{
		GetMesh()->SetPlayRate(1.0f);
	}
	else
	{
		const float AnimationSpeed = bWalk ? WalkAnimationSpeed : MoveAnimationSpeed;
		GetMesh()->SetPlayRate(Speed >= MoveAnimationMinSpeed ? Speed / AnimationSpeed * GetMoveAnimationRateScale() : 0.0f);
	}

	// State is replicated, so every machine opens the jaw for the attack, and a little for the roar
	const bool bRoaring = State == EMonsterState::Alert && GetWorld()->GetTimeSeconds() - AlertStartTime >= AlertRoarDelay;
	const float AttackTarget = State == EMonsterState::Attack ? 1.0f : bRoaring ? AlertJawOpen / FMath::Max(JawAttackOpen, 1.0f) : 0.0f;
	JawAttackAlpha = FMath::FInterpTo(JawAttackAlpha, AttackTarget, GetWorld()->GetDeltaSeconds(), JawAttackBlendSpeed);

	// a walk is slow enough that the head can stay locked ahead the whole time; in an attack it stares at the target
	const float MoveHeadAlpha = bWalking ? 1.0f : FMath::Clamp(Speed / MoveAnimationSpeed, 0.0f, 1.0f);
	const float AttackHeadAlpha = AttackHeadStabilize / FMath::Max(HeadStabilize, KINDA_SMALL_NUMBER);
	HeadSpeedAlpha = bPlayingAttack ? AttackHeadAlpha : FMath::Lerp(MoveHeadAlpha, AttackHeadAlpha, SwingAlpha);

	// attacks will bring their own arm swing, so the reach is for the chase alone
	ArmReachAlpha = FMath::FInterpTo(ArmReachAlpha, State == EMonsterState::Chase || ExecuteVictim ? 1.0f : 0.0f, GetWorld()->GetDeltaSeconds(), ArmReachBlendSpeed);

	// the head lowers for the hunt; State is replicated, so every machine sees it
	HuntDipAlpha = FMath::FInterpTo(HuntDipAlpha, HuntHeadDip > 0.0f && IsHunting() ? 1.0f : 0.0f, GetWorld()->GetDeltaSeconds(), HuntHeadDipSpeed);

	// the hands hold on to the grabbed player's shoulders wherever they are
	bGrabbing = false;

	if (ExecuteVictim)
	{
		if (const ACharacter* Victim = Cast<ACharacter>(ExecuteVictim); Victim && Victim->GetMesh())
		{
			const FTransform Component = GetMesh()->GetComponentTransform();

			for (int32 Side = 0; Side < 2; ++Side)
			{
				GrabTargets[Side] = Component.InverseTransformPosition(Victim->GetMesh()->GetSocketLocation(Side == 0 ? ExecuteGrabBoneLeft : ExecuteGrabBoneRight));
			}

			bGrabbing = true;
		}
	}

	// every machine picks its own twitches; they are only for show
	const float Now = GetWorld()->GetTimeSeconds();

	if (HeadTwitchAngle > 0.0f && Now >= NextHeadTwitchTime)
	{
		HeadTwitchStartTime = Now;
		HeadTwitchAxis = FVector(FMath::FRandRange(-1.0f, 1.0f), FMath::FRandRange(-0.3f, 0.3f), FMath::FRandRange(-1.0f, 1.0f)).GetSafeNormal();
		NextHeadTwitchTime = Now + FMath::FRandRange(HeadTwitchIntervalMin, HeadTwitchIntervalMax);
	}
}

void AMonsterBase::CarryPoseChildren(const FReferenceSkeleton& Skeleton, TArray<FTransform>& Pose, int32 Bone, const FTransform& Before)
{
	CarryChildren(Skeleton, Pose, Bone, Before);
}

FTransform AMonsterBase::GetRestComponentTransform(const FReferenceSkeleton& Skeleton, int32 Bone)
{
	FTransform Rest = FTransform::Identity;
	for (; Bone != INDEX_NONE; Bone = Skeleton.GetParentIndex(Bone))
	{
		Rest = Rest * Skeleton.GetRefBonePose()[Bone];
	}
	return Rest;
}

void AMonsterBase::ApplyFacePose()
{
	TRACE_CPUPROFILER_EVENT_SCOPE(MB_Pose);
	// the engine hands these out read-only, but changing them right after the animation finishes still draws this frame
	TArray<FTransform>& Pose = const_cast<TArray<FTransform>&>(GetMesh()->GetComponentSpaceTransforms());

	// 죽은 몸에는 살아 있을 때의 자세 보정(몸 들썩임, 고개, 입 벌렸다 닫기)을 얹지 않습니다. 숨 쉬듯 움직여 보였습니다
	if (bDead)
	{
		ApplyDeadPose(Pose);
		LastAnimatedPose = Pose;
		return;
	}

	if (bPlayClipsAsMade)
	{
		// only the attack clip goes on top
		ApplyUpperBodySwing(Pose);
	}
	else
	{
		ApplyBodyPose(Pose);
		ApplyHeadPose(Pose);
		ApplyAlertHead(Pose);
		ApplyMouthPose(Pose);
	}
	if (!ExecuteVictim && !bPlayClipsAsMade)
	{
		ApplyChasePose(Pose);
	}
	if (!ExecuteVictim)
	{
		ApplyDuckPose(Pose);
	}
	if (ExecuteVictim)
	{
		ApplyExecutionPose(Pose);

		// 매달린 플레이어는 이번 프레임에 끝난 자세에 맞춰 다시 놓고 시선도 다시 맞춥니다.
		// 틱에서만 하면 한 프레임 전 자세를 따라가서, 빠르게 흔들 때 머리가 화면 가운데에서 밀립니다
		if (HangsVictim())
		{
			UpdateExecutionHold();
			if (ADimhallowCharacter* Hung = Cast<ADimhallowCharacter>(ExecuteVictim)) Hung->RefreshExecutionView();
		}
	}

	// ease out of the last pose before the switch into the new one, adjustments and all, so posture changes fade in too
	const float BlendTime = GetWorld()->GetTimeSeconds() - BlendStartTime;

	if (CurrentBlendTime > 0.0f && BlendTime < CurrentBlendTime && BlendFromPose.Num() == Pose.Num())
	{
		const float Alpha = FMath::SmoothStep(0.0f, 1.0f, BlendTime / CurrentBlendTime);

		for (int32 Bone = 0; Bone < Pose.Num(); ++Bone)
		{
			FTransform Blended;
			Blended.Blend(BlendFromPose[Bone], Pose[Bone], Alpha);
			Pose[Bone] = Blended;
		}
	}

	LastAnimatedPose = Pose;
}

void AMonsterBase::ApplyUpperBodySwing(TArray<FTransform>& Pose)
{
	// a full body attack clip is already playing on the real body, so there is nothing to lay on top
	if (SwingAlpha <= 0.0f || !SwingPoseMesh || bFullBodyAttackAnimation)
	{
		return;
	}

	USkeletalMeshComponent* Body = GetMesh();
	const TArray<FTransform>& Swing = SwingPoseMesh->GetComponentSpaceTransforms();
	const int32 Upper = Body->GetBoneIndex(AttackUpperBodyBone);

	if (Swing.Num() != Pose.Num() || !Pose.IsValidIndex(Upper))
	{
		return;
	}

	const FReferenceSkeleton& Skeleton = Body->GetSkeletalMeshAsset()->GetRefSkeleton();
	const TArray<FTransform> Before = Pose;

	// bones are listed parents first, so each one is placed on its already placed parent
	for (int32 Bone = Upper; Bone < Pose.Num(); ++Bone)
	{
		if (Bone != Upper && !Skeleton.BoneIsChildOf(Bone, Upper))
		{
			continue;
		}

		const int32 Parent = Skeleton.GetParentIndex(Bone);

		if (!Pose.IsValidIndex(Parent))
		{
			continue;
		}

		// the swing's own local turn for this bone, blended with the walk's, on top of where the parent now is
		// the first bone keeps where the walk put it but takes the swing's own angle, so a forward-leaning run doesn't tip the swing down
		if (Bone == Upper)
		{
			Pose[Bone].SetRotation(FQuat::Slerp(Before[Bone].GetRotation(), Swing[Bone].GetRotation(), SwingAlpha).GetNormalized());
			continue;
		}

		const FTransform WalkLocal = Before[Bone].GetRelativeTransform(Before[Parent]);
		const FTransform SwingLocal = Swing[Bone].GetRelativeTransform(Swing[Parent]);
		FTransform Local;
		Local.Blend(WalkLocal, SwingLocal, SwingAlpha);
		Pose[Bone] = Local * Pose[Parent];
	}
}

void AMonsterBase::ApplyBodyPose(TArray<FTransform>& Pose)
{
	USkeletalMeshComponent* Body = GetMesh();
	const FReferenceSkeleton& Skeleton = Body->GetSkeletalMeshAsset()->GetRefSkeleton();

	ApplyWalkPose(Pose);

	// the swing goes on after the walk has steadied the arms, or the steadying would hold them still
	ApplyUpperBodySwing(Pose);

	// in the execution the whole body tips forward from the hips; the legs are put back on the ground below
	if (bPlayingAttack && !FMath::IsNearlyZero(AttackBodyLean))
	{
		const int32 Hips = Body->GetBoneIndex(TEXT("pelvis"));

		if (Pose.IsValidIndex(Hips))
		{
			TurnBone(Skeleton, Pose, Hips, FQuat(FVector::XAxisVector, -FMath::DegreesToRadians(AttackBodyLean)));
		}
	}


	// the body faces +Y with +X to its left, so bending about X tips the chest forward
	if (SpineBones.Num() > 0)
	{
		const float Hunch = SpineHunch + (bWalking ? WalkExtraHunch : 0.0f) + (bPlayingAttack ? AttackExtraHunch : 0.0f);
		const FQuat Bend(FVector::XAxisVector, -FMath::DegreesToRadians(Hunch / SpineBones.Num()));

		for (const FName& Name : SpineBones)
		{
			const int32 Bone = Body->GetBoneIndex(Name);

			if (Pose.IsValidIndex(Bone))
			{
				const FTransform Before = Pose[Bone];
				Pose[Bone].SetRotation(Bend * Before.GetRotation());
				CarryChildren(Skeleton, Pose, Bone, Before);
			}
		}
	}

	// the chest turns a little towards where the head is looking
	if (SpineBones.Num() > 0 && !LookAround.IsNearlyZero())
	{
		const int32 Chest = Body->GetBoneIndex(SpineBones.Last());

		if (Pose.IsValidIndex(Chest))
		{
			TurnBone(Skeleton, Pose, Chest, FQuat(FVector::ZAxisVector, FMath::DegreesToRadians(LookAround.X * LookAroundChestShare)));
		}
	}

	// 처형·맞는 모션처럼 몸 전체를 쓰는 클립은 다리가 떠 보이지 않게 발을 땅에 붙이고, 안 닿으면 골반을 내립니다
	if (PlantsFeet() && AttackFootPlant > 0.0f)
	{
		LowerHipsToGround(Pose);
	}

	ApplyLegWeight(Pose, true);
	ApplyLegWeight(Pose, false);

	// in an execution the chest bends down over the player as the mouth comes down, before the hands are put back on the shoulders
	if (ExecuteVictim && SpineBones.Num() > 0)
	{
		const float Since = GetWorld()->GetTimeSeconds() - ExecuteStartTime - ExecuteBiteStart;
		const float Engulf = FMath::SmoothStep(ExecuteRearTime, ExecuteRearTime + ExecuteEngulfTime, Since);
		const int32 Chest = Body->GetBoneIndex(SpineBones.Last());

		if (Pose.IsValidIndex(Chest) && Engulf > 0.0f)
		{
			TurnBone(Skeleton, Pose, Chest, FQuat(FVector::XAxisVector, -FMath::DegreesToRadians(ExecuteEngulfBend * Engulf)));
		}
	}

	if (ArmReachAlpha > KINDA_SMALL_NUMBER)
	{
		ApplyArmReach(Pose, true);
		ApplyArmReach(Pose, false);
	}

	// half the hunting dip bends the neck down, shared out along it. The body faces +Y with +X to its left, so turning about -X lowers the front
	if (HuntDipAlpha > KINDA_SMALL_NUMBER && HuntNeckBones.Num() > 0)
	{
		const FQuat Bend(FVector::XAxisVector, -FMath::DegreesToRadians(HuntHeadDip * 0.5f * HuntDipAlpha / HuntNeckBones.Num()));

		for (const FName& Name : HuntNeckBones)
		{
			const int32 Bone = Body->GetBoneIndex(Name);

			if (Pose.IsValidIndex(Bone))
			{
				TurnBone(Skeleton, Pose, Bone, Bend);
			}
		}
	}
}

void AMonsterBase::ApplyWalkPose(TArray<FTransform>& Pose)
{
	if (!bWalking)
	{
		// start from the walk's own pose next time
		SteadyBones.Reset();
		return;
	}

	USkeletalMeshComponent* Body = GetMesh();
	const FReferenceSkeleton& Skeleton = Body->GetSkeletalMeshAsset()->GetRefSkeleton();

	// the spine keeps a little of its sway, the arms almost none of their swing. Parents come before their children
	TArray<TPair<FName, float>, TInlineAllocator<12>> Steadied;

	for (const FName& Bone : SpineBones)
	{
		Steadied.Emplace(Bone, WalkBodySway);
	}

	for (const TCHAR* Bone : { TEXT("upperarm_l"), TEXT("lowerarm_l"), TEXT("hand_l"), TEXT("upperarm_r"), TEXT("lowerarm_r"), TEXT("hand_r") })
	{
		Steadied.Emplace(Bone, WalkArmSwing);
	}

	// a zero quaternion marks a bone that has no steady pose yet
	if (SteadyBones.Num() != Steadied.Num())
	{
		SteadyBones.Init(FQuat(0.0f, 0.0f, 0.0f, 0.0f), Steadied.Num());
	}

	// each bone leans towards a slowly following average of itself, which takes the swing out
	const float Follow = 1.0f - FMath::Exp(-GetWorld()->GetDeltaSeconds() / WalkSwaySmoothing);

	for (int32 i = 0; i < Steadied.Num(); ++i)
	{
		const int32 Bone = Body->GetBoneIndex(Steadied[i].Key);
		const int32 Parent = Pose.IsValidIndex(Bone) ? Skeleton.GetParentIndex(Bone) : INDEX_NONE;

		if (!Pose.IsValidIndex(Parent))
		{
			continue;
		}

		const FTransform Before = Pose[Bone];
		FTransform Local = Before.GetRelativeTransform(Pose[Parent]);
		const FQuat Animated = Local.GetRotation();

		FQuat& Steady = SteadyBones[i];
		Steady = Steady.SizeSquared() < 0.5f ? Animated : FQuat::Slerp(Steady, Animated, Follow);

		Local.SetRotation(FQuat::Slerp(Steady, Animated, Steadied[i].Value));
		Pose[Bone] = Local * Pose[Parent];
		CarryChildren(Skeleton, Pose, Bone, Before);
	}

	// the body faces +Y with +X to its left: turning about X swings a hanging arm forward, turning about Y brings it in towards the side
	for (const bool bLeft : { true, false })
	{
		const int32 Upper = Body->GetBoneIndex(bLeft ? TEXT("upperarm_l") : TEXT("upperarm_r"));

		if (Pose.IsValidIndex(Upper))
		{
			const FQuat Forward(FVector::XAxisVector, FMath::DegreesToRadians(WalkArmForward));
			const FQuat Drop(FVector::YAxisVector, FMath::DegreesToRadians(WalkElbowDrop) * (bLeft ? 1.0f : -1.0f));
			TurnBone(Skeleton, Pose, Upper, Forward * Drop);
		}
	}

	// open the fingers of the listed hands to their rest pose. Parents come before their children, so each finger joint builds on the one before
	const TArray<FTransform>& RefPose = Skeleton.GetRefBonePose();

	for (const FName& HandName : WalkRelaxedHands)
	{
		const int32 Hand = Body->GetBoneIndex(HandName);

		if (!Pose.IsValidIndex(Hand))
		{
			continue;
		}

		for (int32 Bone = Hand + 1; Bone < Pose.Num() && Bone < Skeleton.GetNum(); ++Bone)
		{
			bool bOnHand = false;

			for (int32 Parent = Skeleton.GetParentIndex(Bone); Parent != INDEX_NONE; Parent = Skeleton.GetParentIndex(Parent))
			{
				if (Parent == Hand)
				{
					bOnHand = true;
					break;
				}
			}

			if (bOnHand)
			{
				Pose[Bone] = RefPose[Bone] * Pose[Skeleton.GetParentIndex(Bone)];
			}
		}
	}
}

void AMonsterBase::ApplyLegWeight(TArray<FTransform>& Pose, bool bLeft)
{
	USkeletalMeshComponent* Body = GetMesh();
	const FReferenceSkeleton& Skeleton = Body->GetSkeletalMeshAsset()->GetRefSkeleton();

	const int32 Thigh = Body->GetBoneIndex(bLeft ? TEXT("thigh_l") : TEXT("thigh_r"));
	const int32 Calf = Body->GetBoneIndex(bLeft ? TEXT("calf_l") : TEXT("calf_r"));
	const int32 Foot = Body->GetBoneIndex(bLeft ? TEXT("foot_l") : TEXT("foot_r"));
	const int32 Pelvis = Skeleton.GetParentIndex(Thigh);

	if (!Pose.IsValidIndex(Thigh) || !Pose.IsValidIndex(Calf) || !Pose.IsValidIndex(Foot) || !Pose.IsValidIndex(Pelvis))
	{
		return;
	}

	// shorten the stride by pulling the hip's swing part of the way back to its rest pose
	const FTransform ThighBefore = Pose[Thigh];
	FTransform Local = ThighBefore.GetRelativeTransform(Pose[Pelvis]);
	Local.SetRotation(FQuat::Slerp(Skeleton.GetRefBonePose()[Thigh].GetRotation(), Local.GetRotation(), LegSwingScale));
	Pose[Thigh] = Local * Pose[Pelvis];
	CarryChildren(Skeleton, Pose, Thigh, ThighBefore);

	// the body faces +Y, so a foot behind the hip has the lower Y. The further back it is, the closer to the ground it stays
	const float Behind = FMath::Clamp((Pose[Thigh].GetLocation().Y - Pose[Foot].GetLocation().Y) / BackKickBlendDistance, 0.0f, 1.0f);
	const float Ground = RefComponentTransform(Skeleton, Foot).GetLocation().Z;
	FVector Target = Pose[Foot].GetLocation();
	const float Lift = PlantsFeet() ? 1.0f - AttackFootPlant : FMath::Lerp(1.0f, BackKickScale, Behind);
	Target.Z = Ground + FMath::Max(0.0f, Target.Z - Ground) * Lift;

	// the knee bends in the same plane the animation had it in, and the foot keeps its angle
	const FTransform FootBefore = Pose[Foot];
	const FVector Knee = Pose[Calf].GetLocation();
	AnimationCore::SolveTwoBoneIK(Pose[Thigh], Pose[Calf], Pose[Foot], Knee, Target, false, 1.0, 1.0);
	// planted for the attack, the foot stands on its toes the way the rest pose has it; otherwise it keeps the animation's angle
	const FQuat FootRest = RefComponentTransform(Skeleton, Foot).GetRotation();
	Pose[Foot].SetRotation(PlantsFeet() ? FQuat::Slerp(FootBefore.GetRotation(), FootRest, AttackFootPlant) : FootBefore.GetRotation());
	CarryChildren(Skeleton, Pose, Foot, FootBefore);

	// the toes bend back to the rest pose too, so the foot stands on them instead of lying flat
	if (PlantsFeet() && AttackFootPlant > 0.0f)
	{
		const int32 Ball = Body->GetBoneIndex(bLeft ? TEXT("ball_l") : TEXT("ball_r"));

		if (Pose.IsValidIndex(Ball) && Skeleton.GetParentIndex(Ball) == Foot)
		{
			const FTransform BallBefore = Pose[Ball];
			FTransform Planted = Skeleton.GetRefBonePose()[Ball] * Pose[Foot];
			Planted.SetRotation(FQuat::Slerp(BallBefore.GetRotation(), Planted.GetRotation(), AttackFootPlant));
			Pose[Ball] = Planted;
			CarryChildren(Skeleton, Pose, Ball, BallBefore);
		}
	}
}

void AMonsterBase::LowerHipsToGround(TArray<FTransform>& Pose)
{
	USkeletalMeshComponent* Body = GetMesh();
	const FReferenceSkeleton& Skeleton = Body->GetSkeletalMeshAsset()->GetRefSkeleton();

	// how far short of the ground the longer-stretched leg falls, with the foot pulled straight down
	float Drop = 0.0f;
	int32 Pelvis = INDEX_NONE;

	for (const bool bLeft : { true, false })
	{
		const int32 Thigh = Body->GetBoneIndex(bLeft ? TEXT("thigh_l") : TEXT("thigh_r"));
		const int32 Calf = Body->GetBoneIndex(bLeft ? TEXT("calf_l") : TEXT("calf_r"));
		const int32 Foot = Body->GetBoneIndex(bLeft ? TEXT("foot_l") : TEXT("foot_r"));

		if (!Pose.IsValidIndex(Thigh) || !Pose.IsValidIndex(Calf) || !Pose.IsValidIndex(Foot))
		{
			return;
		}

		Pelvis = Skeleton.GetParentIndex(Thigh);
		const float Length = FVector::Dist(Pose[Thigh].GetLocation(), Pose[Calf].GetLocation()) + FVector::Dist(Pose[Calf].GetLocation(), Pose[Foot].GetLocation());
		FVector Target = Pose[Foot].GetLocation();
		Target.Z = RefComponentTransform(Skeleton, Foot).GetLocation().Z;
		// keep a little bend in the knee
		Drop = FMath::Max(Drop, FVector::Dist(Pose[Thigh].GetLocation(), Target) - Length * 0.97f);
	}

	if (Drop <= 0.0f || !Pose.IsValidIndex(Pelvis))
	{
		return;
	}

	const FTransform Before = Pose[Pelvis];
	Pose[Pelvis].AddToTranslation(FVector(0.0f, 0.0f, -Drop * AttackFootPlant));
	CarryChildren(Skeleton, Pose, Pelvis, Before);
}

void AMonsterBase::ApplyArmReach(TArray<FTransform>& Pose, bool bLeft)
{
	USkeletalMeshComponent* Body = GetMesh();
	const FReferenceSkeleton& Skeleton = Body->GetSkeletalMeshAsset()->GetRefSkeleton();

	const int32 Upper = Body->GetBoneIndex(bLeft ? TEXT("upperarm_l") : TEXT("upperarm_r"));
	const int32 Lower = Body->GetBoneIndex(bLeft ? TEXT("lowerarm_l") : TEXT("lowerarm_r"));
	const int32 Hand = Body->GetBoneIndex(bLeft ? TEXT("hand_l") : TEXT("hand_r"));

	if (!Pose.IsValidIndex(Upper) || !Pose.IsValidIndex(Lower) || !Pose.IsValidIndex(Hand))
	{
		return;
	}

	// mirror the offsets for the right side, and take turns lunging each hand forward
	const float Outward = bLeft ? 1.0f : -1.0f;
	const float Phase = GetWorld()->GetTimeSeconds() * ArmGrabRate * UE_TWO_PI + (bLeft ? 0.0f : UE_PI);
	const FVector Shoulder = Pose[Upper].GetLocation();
	const FVector Reach = ArmReachOffset + FVector(0.0f, ArmGrabDistance * FMath::Sin(Phase), 0.0f);
	const FVector Effector = bGrabbing ? GrabTargets[bLeft ? 0 : 1] : Shoulder + FVector(Reach.X * Outward, Reach.Y, Reach.Z);
	// holding the player, the elbows point down as if pulling them in
	const FVector Hint = bGrabbing ? ExecuteElbowHint : ArmReachElbowHint;
	const FVector ElbowTarget = Shoulder + FVector(Hint.X * Outward, Hint.Y, Hint.Z);

	FTransform UpperTo = Pose[Upper], LowerTo = Pose[Lower], HandTo = Pose[Hand];
	AnimationCore::SolveTwoBoneIK(UpperTo, LowerTo, HandTo, ElbowTarget, Effector, false, 1.0, 1.0);

	// the hand's own finger and palm directions, worked out from the rest pose
	const TCHAR* Side = bLeft ? TEXT("l") : TEXT("r");
	const int32 Middle = Body->GetBoneIndex(FName(FString::Printf(TEXT("middle_01_%s"), Side)));
	const int32 Thumb = Body->GetBoneIndex(FName(FString::Printf(TEXT("thumb_01_%s"), Side)));

	if (Pose.IsValidIndex(Middle) && Pose.IsValidIndex(Thumb))
	{
		const FTransform HandRest = RefComponentTransform(Skeleton, Hand);
		const FVector FingersRest = (RefComponentTransform(Skeleton, Middle).GetLocation() - HandRest.GetLocation()).GetSafeNormal();
		const FVector ThumbRest = (RefComponentTransform(Skeleton, Thumb).GetLocation() - HandRest.GetLocation()).GetSafeNormal();
		FVector PalmRest = FVector::CrossProduct(FingersRest, ThumbRest).GetSafeNormal();

		// at rest the palm faces the body
		if (PalmRest.X * Outward > 0.0f)
		{
			PalmRest = -PalmRest;
		}

		// fingers pitched up or down from straight ahead, the palm facing the ground and rolled in towards the other hand as if to close on the target
		const float Pitch = FMath::DegreesToRadians(ClawFingerPitch);
		const float Roll = FMath::DegreesToRadians(ClawPalmTurnIn);
		const FVector Fingers(0.0f, FMath::Cos(Pitch), FMath::Sin(Pitch));
		const FVector Down = (-FVector::ZAxisVector + Fingers * Fingers.Z).GetSafeNormal();
		const FVector Inward = FVector::CrossProduct(Fingers, Down).GetSafeNormal() * (FVector::CrossProduct(Fingers, Down).X * Outward > 0.0f ? -1.0f : 1.0f);
		const FVector Palm = (Down * FMath::Cos(Roll) + Inward * FMath::Sin(Roll)).GetSafeNormal();

		const FQuat RestFrame = FRotationMatrix::MakeFromXY(FingersRest, PalmRest).ToQuat();
		const FQuat ReachFrame = FRotationMatrix::MakeFromXY(Fingers, Palm).ToQuat();
		HandTo.SetRotation(ReachFrame * RestFrame.Inverse() * HandRest.GetRotation());
	}
	else
	{
		// no fingers to aim, so the hand just keeps its angle to the forearm
		HandTo.SetRotation(LowerTo.GetRotation() * Pose[Lower].GetRotation().Inverse() * Pose[Hand].GetRotation());
	}

	const FTransform HandBefore = Pose[Hand];
	Pose[Upper].Blend(Pose[Upper], UpperTo, ArmReachAlpha);
	Pose[Lower].Blend(Pose[Lower], LowerTo, ArmReachAlpha);
	Pose[Hand].Blend(Pose[Hand], HandTo, ArmReachAlpha);
	CarryChildren(Skeleton, Pose, Hand, HandBefore);

	if (!Pose.IsValidIndex(Middle) || !Pose.IsValidIndex(Thumb))
	{
		return;
	}

	// spread the fingers wide and hook them like claws, flexing as if itching to grab
	const FVector PalmNow = (Pose[Middle].GetLocation() - Pose[Hand].GetLocation()).GetSafeNormal();
	const FVector ThumbSide = Pose[Thumb].GetLocation() - Pose[Middle].GetLocation();
	FVector PalmNormal = FVector::CrossProduct(PalmNow, ThumbSide).GetSafeNormal();

	// the palm faces down while reaching
	if (PalmNormal.Z > 0.0f)
	{
		PalmNormal = -PalmNormal;
	}

	const float Flex = 0.5f + 0.5f * FMath::Sin(GetWorld()->GetTimeSeconds() * ArmGrabRate * UE_TWO_PI + (bLeft ? 0.0f : UE_PI));
	const float Curl = FMath::DegreesToRadians((ClawCurl + ClawFlex * Flex) * ArmReachAlpha);

	struct FFinger { const TCHAR* Name; float Spread; float CurlScale; };
	static const FFinger Fingers[] = {
		{ TEXT("thumb"), 2.5f, 0.5f }, { TEXT("index"), 1.0f, 1.0f }, { TEXT("middle"), 0.0f, 1.0f },
		{ TEXT("ring"), -1.0f, 1.0f }, { TEXT("pinky"), -2.0f, 1.0f } };

	for (const FFinger& Finger : Fingers)
	{
		int32 Joints[3];

		for (int32 Joint = 0; Joint < 3; ++Joint)
		{
			Joints[Joint] = Body->GetBoneIndex(FName(FString::Printf(TEXT("%s_%02d_%s"), Finger.Name, Joint + 1, Side)));
		}

		if (!Pose.IsValidIndex(Joints[0]) || !Pose.IsValidIndex(Joints[2]))
		{
			continue;
		}

		// fan out about the palm normal, towards the thumb side for positive spread
		const FVector Direction = (Pose[Joints[1]].GetLocation() - Pose[Joints[0]].GetLocation()).GetSafeNormal();
		const float SpreadSign = FVector::DotProduct(FVector::CrossProduct(PalmNormal, Direction), ThumbSide) > 0.0f ? 1.0f : -1.0f;
		TurnBone(Skeleton, Pose, Joints[0], FQuat(PalmNormal, SpreadSign * FMath::DegreesToRadians(ClawSpread * Finger.Spread * ArmReachAlpha)));

		// bend each joint towards the palm. The last joint has no bone after it, so it bends across the segment before it
		for (int32 Joint = 0; Joint < 3; ++Joint)
		{
			const int32 From = Joint < 2 ? Joints[Joint] : Joints[1];
			const int32 To = Joint < 2 ? Joints[Joint + 1] : Joints[2];

			if (!Pose.IsValidIndex(Joints[Joint]) || !Pose.IsValidIndex(From) || !Pose.IsValidIndex(To))
			{
				continue;
			}

			const FVector Along = (Pose[To].GetLocation() - Pose[From].GetLocation()).GetSafeNormal();
			const FVector Hinge = FVector::CrossProduct(Along, PalmNormal).GetSafeNormal();
			TurnBone(Skeleton, Pose, Joints[Joint], FQuat(Hinge, Curl * Finger.CurlScale));
		}
	}
}

void AMonsterBase::ApplyHeadPose(TArray<FTransform>& Pose)
{
	USkeletalMeshComponent* Body = GetMesh();
	const int32 Head = Body->GetBoneIndex(HeadBone);

	if (!Pose.IsValidIndex(Head))
	{
		return;
	}

	const FReferenceSkeleton& Skeleton = Body->GetSkeletalMeshAsset()->GetRefSkeleton();

	// the head's rest orientation looks straight ahead; hold it there while the body heaves underneath
	FTransform Rest = FTransform::Identity;

	for (int32 Bone = Head; Bone != INDEX_NONE; Bone = Skeleton.GetParentIndex(Bone))
	{
		Rest = Rest * Skeleton.GetRefBonePose()[Bone];
	}

	const FTransform Before = Pose[Head];
	FQuat Rotation = FQuat::Slerp(Before.GetRotation(), Rest.GetRotation(), FMath::Clamp(HeadStabilize * HeadSpeedAlpha, 0.0f, 1.0f));

	// the other half of the hunting dip tips the head itself, after the steadying so it isn't undone
	if (HuntDipAlpha > KINDA_SMALL_NUMBER)
	{
		const float HeadShare = HuntNeckBones.Num() > 0 ? 0.5f : 1.0f;
		Rotation = FQuat(FVector::XAxisVector, -FMath::DegreesToRadians(HuntHeadDip * HeadShare * HuntDipAlpha)) * Rotation;
	}

	// turn to wherever it is looking around: up or down about the side axis, then left or right about the up axis
	if (!LookAround.IsNearlyZero())
	{
		const FQuat Yaw(FVector::ZAxisVector, FMath::DegreesToRadians(LookAround.X));
		const FQuat Pitch(FVector::XAxisVector, FMath::DegreesToRadians(LookAround.Y));
		Rotation = Yaw * Pitch * Rotation;
	}

	// a sharp jerk that snaps out and eases back. The head stays locked on during an attack
	const float TwitchTime = GetWorld()->GetTimeSeconds() - HeadTwitchStartTime;

	if (TwitchTime < HeadTwitchDuration && !bPlayingAttack && SwingAlpha <= 0.0f && State != EMonsterState::Alert)
	{
		const float Twitch = FMath::Sin(UE_PI * FMath::Pow(TwitchTime / HeadTwitchDuration, 0.4f));
		Rotation = FQuat(HeadTwitchAxis, FMath::DegreesToRadians(HeadTwitchAngle * Twitch)) * Rotation;
	}

	Pose[Head].SetRotation(Rotation.GetNormalized());

	// everything on the head turns with it
	CarryChildren(Skeleton, Pose, Head, Before);
}

void AMonsterBase::ApplyMouthPose(TArray<FTransform>& Pose)
{
	USkeletalMeshComponent* Body = GetMesh();
	const int32 Jaw = Body->GetBoneIndex(JawBone);

	if (!Pose.IsValidIndex(Jaw))
	{
		return;
	}

	const float Time = GetWorld()->GetTimeSeconds();
	const float Breath = 0.5f + 0.5f * FMath::Sin(Time * JawBreathRate * UE_TWO_PI);
	const float Open = FMath::Lerp(JawRestOpen + JawBreathOpen * Breath, JawAttackOpen, JawAttackAlpha);

	// the jaw's own side axis is its hinge; turning its front downwards opens the mouth
	const FTransform JawBefore = Pose[Jaw];
	const FVector Side = JawBefore.GetUnitAxis(EAxis::X);
	const FVector Up = JawBefore.GetUnitAxis(EAxis::Z);
	Pose[Jaw] = FTransform(FQuat(JawHingeAxis.GetSafeNormal(), -FMath::DegreesToRadians(Open))) * JawBefore;

	// the tongue rests on the jaw, so it swings down with it before swaying on its own
	const FTransform JawMove = JawBefore.Inverse() * Pose[Jaw];

	TArray<int32> Tongue;

	for (const FName& Bone : TongueBones)
	{
		const int32 Index = Body->GetBoneIndex(Bone);

		if (Pose.IsValidIndex(Index))
		{
			Pose[Index] = Pose[Index] * JawMove;
			Tongue.Add(Index);
		}
	}

	// each bone turns about its own root and carries the bones after it, lagging a little behind the one before
	for (int32 i = 0; i < Tongue.Num(); ++i)
	{
		const float Phase = Time * TongueSwayRate * UE_TWO_PI - i * 0.8f;
		const FQuat Sway = FQuat(Side, FMath::DegreesToRadians(TongueSwayAngle * FMath::Sin(Phase)))
			* FQuat(Up, FMath::DegreesToRadians(TongueSideSwayAngle * FMath::Sin(Phase * 0.7f)));
		const FVector Pivot = Pose[Tongue[i]].GetLocation();

		for (int32 j = i; j < Tongue.Num(); ++j)
		{
			FTransform& Bone = Pose[Tongue[j]];
			Bone.SetLocation(Pivot + Sway.RotateVector(Bone.GetLocation() - Pivot));
			Bone.SetRotation(Sway * Bone.GetRotation());
		}
	}
}

void AMonsterBase::TickWander()
{
	TickWanderAround(GetWanderCentre(), WanderRadius);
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

void AMonsterBase::SetNavigationBuilding(bool bBuild)
{
	if (!NavInvoker || NavInvoker->IsActive() == bBuild)
	{
		return;
	}

	// the component registers with the navigation system on Activate and unregisters on Deactivate,
	// so its tiles are built again or dropped once nothing else needs them
	if (bBuild)
	{
		NavInvoker->Activate();
	}
	else
	{
		NavInvoker->Deactivate();
	}
}

bool AMonsterBase::IsNavigationBuilding() const
{
	return NavInvoker && NavInvoker->IsActive();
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

		if (NavSystem->GetRandomReachablePointInRadius(Origin, Radius, NavLocation) && IsWanderPointAllowed(NavLocation.Location)
			&& !AMonsterSafeZone::IsPointSafe(this, NavLocation.Location))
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

	// never walk into a safe zone, even if something inside it was somehow picked as a goal
	if (AMonsterSafeZone::IsPointSafe(this, Goal))
	{
		StopMove();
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

bool AMonsterBase::CanSeePoint(const FVector& Point, const AActor* IgnoreActor, bool bIgnoreCone, float Range) const
{
	// a safe zone such as the shelter hides whoever and whatever is inside it
	if (AMonsterSafeZone::IsPointSafe(this, Point))
	{
		return false;
	}

	const FVector Eyes = GetPawnViewLocation();
	const FVector ToPoint = Point - Eyes;

	// in range?
	if (ToPoint.SizeSquared() > FMath::Square(Range > 0.0f ? Range : SightRange))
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

		const auto* Player = Cast<ADimhallowCharacter>(PlayerPawn);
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

bool AMonsterBase::IsLightSourceRelevant(const ULightSourceComponent* LightSource) const
{
	// light made inside a safe zone does not give the players in there away
	return LightSource && !AMonsterSafeZone::IsPointSafe(this, LightSource->GetSourceLocation());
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

	// too soon after the last swing: keep closing in instead of standing there
	const float Now = GetWorld()->GetTimeSeconds();

	if (Now < LastAttackStartTime + AttackCooldown)
	{
		// run on through and past it rather than pulling up on top of it
		FVector Through = (AimLocation - GetActorLocation()).GetSafeNormal2D();

		if (Through.IsNearlyZero())
		{
			Through = GetActorForwardVector().GetSafeNormal2D();
		}

		FVector Past = AimLocation + Through * AttackCarryDistance;

		if (!ProjectToNav(Past))
		{
			Past = AimLocation;
		}

		MoveToward(Past, FMath::Max(GetVelocity().Size2D(), ChaseSpeed), 10.0f);

		// don't speed up again from a standstill while running on past it
		if (GetVelocity().Size2D() < ChaseSpeed)
		{
			GetCharacterMovement()->Velocity = Through * ChaseSpeed + FVector(0.0f, 0.0f, GetVelocity().Z);
		}

		return;
	}

	LastAttackStartTime = Now;

	// remember how we were moving before the state change stops us, then carry on the same way at the same pace
	const FVector Velocity = GetVelocity();
	// standing still, like on arriving at a flare, it lunges on at the chase pace and swings on the way past
	const float Pace = FMath::Max(Velocity.Size2D(), ChaseSpeed);
	FVector Heading = Velocity.GetSafeNormal2D();

	if (Heading.IsNearlyZero())
	{
		Heading = (AimLocation - GetActorLocation()).GetSafeNormal2D();
	}

	// standing right on what we strike at, like a flare under our feet: lunge on the way we face
	if (Heading.IsNearlyZero())
	{
		Heading = GetActorForwardVector().GetSafeNormal2D();
	}

	SetState(EMonsterState::Attack);
	AttackStartLocation = GetActorLocation();

	const float SwingTime = AttackResumeDelay + 0.3f;
	const FVector Ahead = GetActorLocation() + Heading * FMath::Max(AttackCarryDistance, Pace * SwingTime);
	FVector Goal = Ahead;

	if (!ProjectToNav(Goal))
	{
		Goal = AimLocation;
	}

	if (bFullBodyAttackAnimation)
	{
		// the clip plants the feet and steps in by itself, so running on would slide the body out from under them
		StopMove();
		GetCharacterMovement()->StopMovementImmediately();
	}
	else
	{
		MoveToward(Goal, Pace, 10.0f);

		// the state change stopped us for a moment; carry on straight at full pace (at least the chase speed) at once.
		// Arriving at the end of the chase path can leave us standing, and speeding up again from there slowed the swing
		GetCharacterMovement()->Velocity = Heading * Pace + FVector(0.0f, 0.0f, Velocity.Z);
	}

	// face the aim location, turning left and right only. If we're standing right on it, keep facing the way we came
	AttackDirection = (AimLocation - GetActorLocation()).GetSafeNormal2D();

	if (AttackDirection.IsNearlyZero())
	{
		AttackDirection = GetActorForwardVector().GetSafeNormal2D();
	}

	SetActorRotation(FRotator(0.0f, AttackDirection.Rotation().Yaw, 0.0f));

	bAttacking = true;

	// every machine plays the swing; clients start it when the count arrives
	++AttackCount;
	PlayAttackAnimation();

	GetWorld()->GetTimerManager().SetTimer(AttackTimer, this, &AMonsterBase::DealAttackDamage, FMath::Max(AttackWindup, KINDA_SMALL_NUMBER), false);
}

void AMonsterBase::StartExecution(APawn* Victim)
{
	ADimhallowCharacter* Player = Cast<ADimhallowCharacter>(Victim);

	if (!HasAuthority() || !Player || Player->IsBeingExecuted())
	{
		GetWorld()->GetTimerManager().SetTimer(AttackTimer, this, &AMonsterBase::FinishAttack, FMath::Max(AttackCooldown, KINDA_SMALL_NUMBER), false);
		return;
	}

	// 처형할 자리가 없으면(좁은 방, 낮은 천장, 앞이 막힘) 처형 대신 이 한 번으로 그 자리에서 기절시킵니다
	FVector Stand = GetActorLocation();
	if (!HasRoomToExecute(Player, &Stand))
	{
		UE_LOG(LogDimhallow, Log, TEXT("[Execution][Server] %s has no room to execute %s and downs them with a blow"), *GetName(), *Player->GetName());
		if (const UHealthComponent* Health = Player->FindComponentByClass<UHealthComponent>())
			UGameplayStatics::ApplyDamage(Player, FMath::Max(Health->GetCurrentHealth(), 1.0f), GetController(), this, UDamageType::StaticClass());
		GetWorld()->GetTimerManager().SetTimer(AttackTimer, this, &AMonsterBase::FinishAttack, FMath::Max(AttackCooldown, KINDA_SMALL_NUMBER), false);
		return;
	}

	// turn the whole body to where the player is now, not the way the swing started: after rushing past and
	// turning round, the old direction can point behind us, which bent only the head and hands backwards
	// 앞자리가 나무 등에 막혀 반 걸음 물러서야 처형할 수 있으면 물러섭니다. 붙잡힌 사람은 지금 자리에 그대로 둡니다
	if (!Stand.Equals(GetActorLocation(), 1.0f)) SetActorLocation(Stand, false, nullptr, ETeleportType::TeleportPhysics);
	FVector Facing = (Player->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();

	if (Facing.IsNearlyZero())
	{
		Facing = AttackDirection.IsNearlyZero() ? GetActorForwardVector().GetSafeNormal2D() : AttackDirection;
	}

	AttackDirection = Facing;
	GetCharacterMovement()->StopMovementImmediately();
	SetActorRotation(FRotator(0.0f, Facing.Rotation().Yaw, 0.0f));

	// pull them in front, facing back
	const FVector Hold = GetActorLocation() + Facing * ExecuteHoldDistance;
	Player->SetActorLocationAndRotation(FVector(Hold.X, Hold.Y, Player->GetActorLocation().Z), (-Facing).Rotation(), false, nullptr, ETeleportType::TeleportPhysics);
	if (AController* PlayerController = Player->GetController()) PlayerController->SetControlRotation((-Facing).Rotation());
	Player->BeginExecutionOnServer(this);
	OnExecutionGrab(Player);

	StopMove();
	ExecuteVictim = Player;
	PlayExecuteAnimation();
	ForceNetUpdate();

	GetWorld()->GetTimerManager().SetTimer(AttackTimer, this, &AMonsterBase::FinishExecution, FMath::Max(GetExecuteDuration(), KINDA_SMALL_NUMBER), false);
}

void AMonsterBase::StartAlert(const FVector& Location)
{
	if (!HasAuthority())
	{
		return;
	}

	// the body stays exactly where it is, facing the same way; only the head turns
	SetState(EMonsterState::Alert);
	StopMove();
	GetCharacterMovement()->StopMovementImmediately();
	AlertLocation = Location;
	AlertEndTime = GetWorld()->GetTimeSeconds() + AlertDuration;
	ForceNetUpdate();
}

bool AMonsterBase::IsCalmAndFar() const
{
	if (State != EMonsterState::Wander && State != EMonsterState::Calm && State != EMonsterState::Linger) return false;
	if (IsHunting()) return false;
	const FVector Here = GetActorLocation();
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		const APawn* Pawn = It->Get() ? It->Get()->GetPawn() : nullptr;
		if (Pawn && FVector::DistSquared(Pawn->GetActorLocation(), Here) <= FMath::Square(FarThinkDistance)) return false;
	}
	return true;
}

bool AMonsterBase::IsHunting() const
{
	return State == EMonsterState::Chase || State == EMonsterState::Attack || ExecuteVictim
		|| (State == EMonsterState::Alert && GetWorld()->GetTimeSeconds() - AlertStartTime >= AlertRoarDelay);
}

void AMonsterBase::UpdateEyes(float DeltaSeconds)
{
	if (!EyeMaterial)
	{
		return;
	}

	// they light up with the roar and go out once the hunt is over
	const float Target = IsHunting() ? 1.0f : 0.0f;
	EyeAlpha = FMath::FInterpConstantTo(EyeAlpha, Target, DeltaSeconds, EyeFadeSpeed * (Target > EyeAlpha ? 2.0f : 1.0f));

	// 이 컴퓨터 화면(관전 중이면 보고 있는 사람 시점)이 가까이 와야 눈이 보입니다. 멀리서 빛나는 눈으로 들키지 않게 합니다.
	float Shown = EyeAlpha;
	if (EyeShowDistance > 0.0f && Shown > 0.0f)
	{
		const APlayerController* Viewer = GEngine ? GEngine->GetFirstLocalPlayerController(GetWorld()) : nullptr;
		const FVector EyesAt = GetMesh()->GetComponentTransform().TransformPosition(EyeLocation);
		const float Distance = Viewer && Viewer->PlayerCameraManager
			? static_cast<float>(FVector::Dist(Viewer->PlayerCameraManager->GetCameraLocation(), EyesAt)) : TNumericLimits<float>::Max();
		Shown *= 1.0f - FMath::Clamp((Distance - EyeShowDistance) / FMath::Max(1.0f, EyeShowFadeDistance), 0.0f, 1.0f);
	}
	EyeMaterial->SetScalarParameterValue(TEXT("EyeGlow"), EyeGlowIntensity * Shown);

	if (EyeLight)
	{
		EyeLight->SetVisibility(Shown > KINDA_SMALL_NUMBER);
		EyeLight->SetIntensity(EyeLightIntensity * Shown);
	}
}

void AMonsterBase::ApplyAlertHead(TArray<FTransform>& Pose)
{
	if (State != EMonsterState::Alert)
	{
		return;
	}

	USkeletalMeshComponent* Body = GetMesh();
	const int32 Head = Body->GetBoneIndex(HeadBone);

	if (!Pose.IsValidIndex(Head))
	{
		return;
	}

	// snap round fast, left or right and up or down, towards what we noticed. The body faces +Y with +X to its left
	const float Turn = FMath::SmoothStep(0.0f, AlertHeadTurnTime, static_cast<float>(GetWorld()->GetTimeSeconds() - AlertStartTime));
	const FVector Target = Body->GetComponentTransform().InverseTransformPosition(AlertLocation);
	const FVector ToTarget = Target - Pose[Head].GetLocation();
	const float Yaw = FMath::Clamp(FMath::RadiansToDegrees(FMath::Atan2(-ToTarget.X, ToTarget.Y)), -AlertMaxHeadYaw, AlertMaxHeadYaw);
	const float Pitch = FMath::Clamp(FMath::RadiansToDegrees(FMath::Atan2(ToTarget.Z, FVector2D(ToTarget.X, ToTarget.Y).Size())), -40.0f, 40.0f);
	const FQuat Look = FQuat(FVector::ZAxisVector, FMath::DegreesToRadians(Yaw * Turn)) * FQuat(FVector::XAxisVector, FMath::DegreesToRadians(Pitch * Turn));

	const FTransform Before = Pose[Head];
	Pose[Head].SetRotation((Look * Before.GetRotation()).GetNormalized());
	CarryChildren(Body->GetSkeletalMeshAsset()->GetRefSkeleton(), Pose, Head, Before);
}

void AMonsterBase::CheckTouchAttack()
{
	// 지난 확인 때 자리부터 지금 자리까지 지나온 길 전체에서 닿았는지 봅니다. 프레임이 낮아 한 번에 많이 움직여도 스친 사람을 놓치지 않습니다.
	// 확인을 건너뛰는 동안(처형 중, 매달려 있는 중, 판 시작 전)에도 자리는 매번 갱신하고, 한 번에 TouchSweepMaxDistance보다 크게 옮겨졌으면
	// (매달린 데서 떨어지기, 끼어서 되돌려 놓기 같은 순간 이동) 지나온 길로 보지 않고 지금 자리만 봅니다
	const FVector Here = GetActorLocation();
	FVector From = bHasTouchCheckLocation ? LastTouchCheckLocation : Here;
	if (FVector::DistSquared(From, Here) > FMath::Square(TouchSweepMaxDistance)) From = Here;
	LastTouchCheckLocation = Here;
	bHasTouchCheckLocation = true;

	// a monster mid-execution is busy; one without an execution waits for its attack to finish
	// 맞아서 멈칫하는 동안은 닿아도 잡지 않습니다
	if (!HasAuthority() || ExecuteVictim || IsStunned() || !ARoundState::IsPlaying(GetWorld()) || bAttacking || !CanTouchAttack())
	{
		return;
	}

	const UCapsuleComponent* Body = GetCapsuleComponent();

	for (TActorIterator<ADimhallowCharacter> It(GetWorld()); It; ++It)
	{
		ADimhallowCharacter* Player = *It;

		if (!Player->CanPlay() || Player->IsGrabProtected())
		{
			continue;
		}

		const UCapsuleComponent* Other = Player->GetCapsuleComponent();
		const FVector Closest = FMath::ClosestPointOnSegment(Player->GetActorLocation(), From, Here);
		const FVector Offset = Player->GetActorLocation() - Closest;
		const float Reach = Body->GetScaledCapsuleRadius() + Other->GetScaledCapsuleRadius() + TouchAttackMargin;
		const float Height = Body->GetScaledCapsuleHalfHeight() + Other->GetScaledCapsuleHalfHeight();

		if (Offset.SizeSquared2D() > FMath::Square(Reach) || FMath::Abs(Offset.Z) > Height)
		{
			continue;
		}

		// 닿으면 하던 일을 멈추고 그 사람 쪽으로 돌아서 공격을 휘두릅니다. 바로 잡지 않고, 맞았는지는 공격 판정이 정합니다
		AttackDirection = Offset.GetSafeNormal2D();
		SetActorRotation(FRotator(0.0f, AttackDirection.Rotation().Yaw, 0.0f));
		StartAttack(Player->GetActorLocation());
		return;
	}
}

void AMonsterBase::UpdateExecutionHold()
{
	APawn* Victim = ExecuteVictim;

	if (!HasAuthority() || !Victim)
	{
		return;
	}

	// pulled in from where the grab caught them, until the mouth has come down over their head
	const float Time = GetWorld()->GetTimeSeconds() - ExecuteStartTime;
	const float Pull = FMath::SmoothStep(ExecuteBiteStart, ExecuteBiteStart + ExecuteRearTime + ExecuteEngulfTime, Time);
	const float Distance = FMath::Lerp(ExecuteHoldDistance, ExecutePullDistance, Pull);
	const FVector Facing = AttackDirection.IsNearlyZero() ? GetActorForwardVector().GetSafeNormal2D() : AttackDirection;
	const FVector Hold = GetActorLocation() + Facing * Distance;
	Victim->SetActorLocation(FVector(Hold.X, Hold.Y, Victim->GetActorLocation().Z), false, nullptr, ETeleportType::None);

	// keep the body facing the player for the whole execution, even if something nudged it round
	SetActorRotation(FRotator(0.0f, Facing.Rotation().Yaw, 0.0f));
}

void AMonsterBase::FinishExecution()
{
	ADimhallowCharacter* Player = Cast<ADimhallowCharacter>(ExecuteVictim);
	ExecuteVictim = nullptr;
	OnRep_ExecuteVictim();
	ForceNetUpdate();

	// let go, then down the player. The execution always downs, whatever their health
	if (IsValid(Player))
	{
		OnExecutionRelease(Player);
		Player->EndExecutionOnServer();

		if (ARoundState::IsPlaying(GetWorld()))
		{
			if (const UHealthComponent* Health = Player->FindComponentByClass<UHealthComponent>())
			{
				UGameplayStatics::ApplyDamage(Player, FMath::Max(Health->GetCurrentHealth(), 1.0f), GetController(), this, UDamageType::StaticClass());
			}
		}
	}

	GetWorld()->GetTimerManager().SetTimer(AttackTimer, this, &AMonsterBase::FinishAttack, FMath::Max(AttackCooldown * 0.5f, KINDA_SMALL_NUMBER), false);
}

void AMonsterBase::ReleaseExecution()
{
	if (ADimhallowCharacter* Player = Cast<ADimhallowCharacter>(ExecuteVictim))
	{
		// 처형 도중에 풀려난 사람은 경직이 끝나자마자 다시 잡히지 않게 잠깐 보호합니다
		Player->ExecutionReleaseTime = GetWorld()->GetTimeSeconds();
		OnExecutionRelease(Player);
		Player->EndExecutionOnServer();
	}

	ExecuteVictim = nullptr;
	OnRep_ExecuteVictim();
}

void AMonsterBase::OnRep_ExecuteVictim()
{
	if (ExecuteVictim)
	{
		PlayExecuteAnimation();
	}
	else
	{
		SetExecuteFaceLight(false);
	}
}

void AMonsterBase::PlayExecuteAnimation()
{
	ExecuteStartTime = GetWorld()->GetTimeSeconds();

	// the execution sound first, then the bite the moment the jaw closes on the head
	if (GetNetMode() != NM_DedicatedServer)
	{
		PlayMonsterSound(ExecuteSound, AttackSoundRadius, ExecuteSoundVolume, HeadBone);
		if (ExecuteScreamSounds.Num() > 0)
		{
			PlayMonsterSound(ExecuteScreamSounds[FMath::RandRange(0, ExecuteScreamSounds.Num() - 1)], AttackSoundRadius, ExecuteScreamVolume, HeadBone, 0.04f);
		}
		GetWorld()->GetTimerManager().ClearTimer(ExecuteBiteSoundTimer);
		if (ExecuteBiteSound)
		{
			const float BiteAt = ExecuteBiteSoundTime >= 0.0f ? ExecuteBiteSoundTime : GetExecuteEngulfedTime() + ExecuteBiteCloseTime * 0.5f;
			GetWorld()->GetTimerManager().SetTimer(ExecuteBiteSoundTimer, FTimerDelegate::CreateWeakLambda(this, [this]()
			{
				if (ExecuteVictim) PlayMonsterSound(ExecuteBiteSound, AttackSoundRadius, 1.0f, ExecuteMouthBone, 0.05f);
			}), FMath::Max(BiteAt, 0.01f), false);
		}
	}

	if (!ExecuteAnimation || !GetMesh()->GetSkeletalMeshAsset() || GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

	BlendFromPose = LastAnimatedPose;
	BlendStartTime = GetWorld()->GetTimeSeconds();
	CurrentBlendTime = AnimationBlendTime;
	PlayingAnimation = ExecuteAnimation;
	bPlayingAttack = true;
	bSwinging = false;
	SwingAlpha = 0.0f;
	GetMesh()->PlayAnimation(ExecuteAnimation, false);
	GetMesh()->SetPlayRate(ExecuteAnimationRate);
}

void AMonsterBase::TurnPoseBone(const FReferenceSkeleton& Skeleton, TArray<FTransform>& Pose, int32 Bone, const FQuat& Turn)
{
	TurnBone(Skeleton, Pose, Bone, Turn);
}

FTransform AMonsterBase::GetRefComponentTransform(const FReferenceSkeleton& Skeleton, int32 Bone)
{
	return RefComponentTransform(Skeleton, Bone);
}

bool AMonsterBase::ShouldBlackOutVictim(const FVector& Eyes) const
{
	// 입이 눈앞까지 내려와 머리를 덮기 직전에 까맣게 합니다. 고개를 들었다가 내려오기 시작한 뒤에만 봅니다
	const float Time = GetExecuteTime();
	if (Time < GetExecuteDescendTime())
	{
		return false;
	}

	const ADimhallowCharacter* Victim = Cast<ADimhallowCharacter>(ExecuteVictim);
	const float Distance = Victim ? Victim->ExecutionBlackoutDistance : 28.0f;
	return FVector::Dist(GetMouthLocation(), Eyes) <= Distance || Time >= GetExecuteEngulfedTime();
}

FVector AMonsterBase::GetMouthLocation() const
{
	const USkeletalMeshComponent* Body = GetMesh();
	return Body && Body->DoesSocketExist(ExecuteMouthBone) ? Body->GetSocketLocation(ExecuteMouthBone)
		: Body ? Body->GetSocketLocation(HeadBone) : GetActorLocation();
}

void AMonsterBase::SetExecuteFaceLight(bool bOn)
{
	if (!bOn)
	{
		if (ExecuteFaceLight) ExecuteFaceLight->DestroyComponent();
		ExecuteFaceLight = nullptr;
		return;
	}

	if (ExecuteFaceLight || ExecuteFaceLightIntensity <= 0.0f || !GetMesh()) return;

	// a plain light, not a light source: monsters don't see it, and it only exists on the grabbed player's machine
	ExecuteFaceLight = NewObject<UPointLightComponent>(this);
	ExecuteFaceLight->SetMobility(EComponentMobility::Movable);
	ExecuteFaceLight->SetIntensityUnits(ELightUnits::Candelas);
	ExecuteFaceLight->SetIntensity(ExecuteFaceLightIntensity);
	ExecuteFaceLight->SetAttenuationRadius(ExecuteFaceLightRadius);
	ExecuteFaceLight->SetLightColor(ExecuteFaceLightColor);
	ExecuteFaceLight->SetCastShadows(false);
	ExecuteFaceLight->SetupAttachment(GetMesh(), HeadBone);
	// in front of the face, a little below, so it lights the mouth and teeth
	ExecuteFaceLight->SetRelativeLocation(FVector(0.0f, 0.0f, 0.0f));
	ExecuteFaceLight->RegisterComponent();
	ExecuteFaceLight->SetWorldLocation(GetMouthLocation() + GetActorForwardVector() * 35.0f - FVector(0.0f, 0.0f, 10.0f));
}

void AMonsterBase::ApplyChewPose(TArray<FTransform>& Pose)
{
	const ACharacter* Victim = Cast<ACharacter>(ExecuteVictim);
	USkeletalMeshComponent* Body = GetMesh();
	const int32 Head = Body->GetBoneIndex(HeadBone);
	const int32 Jaw = Body->GetBoneIndex(JawBone);
	const int32 Mouth = Body->GetBoneIndex(ExecuteMouthBone);

	if (!Victim || !Victim->GetMesh() || !Pose.IsValidIndex(Head))
	{
		return;
	}

	const FReferenceSkeleton& Skeleton = Body->GetSkeletalMeshAsset()->GetRefSkeleton();
	const float Time = GetWorld()->GetTimeSeconds() - ExecuteStartTime - ExecuteBiteStart;

	// rear up with the jaw gaping, come down over the player's head, then bite once
	const float Rise = FMath::SmoothStep(-0.2f, ExecuteRearTime, Time);
	const float Engulf = FMath::SmoothStep(ExecuteRearTime, ExecuteRearTime + ExecuteEngulfTime, Time);

	if (Rise <= 0.0f)
	{
		return;
	}

	// one clean bite: the jaw snaps shut once the mouth is over the player's head, and stays shut
	const float BiteTime = FMath::Max(0.0f, Time - ExecuteRearTime - ExecuteEngulfTime);
	const float Snap = FMath::SmoothStep(0.0f, ExecuteBiteCloseTime, BiteTime);
	const float Open = 1.0f - Snap;

	// face the player's head, tipped up while rearing; the body faces +Y with +X to its left
	const FVector VictimHead = Body->GetComponentTransform().InverseTransformPosition(Victim->GetMesh()->GetSocketLocation(TEXT("head")));
	const FVector ToVictim = (VictimHead - Pose[Head].GetLocation()).GetSafeNormal();
	const FQuat Aim = FQuat::Slerp(FQuat::Identity, FQuat::FindBetweenNormals(FVector::YAxisVector, ToVictim), Rise);
	const FQuat Rear(FVector::XAxisVector, FMath::DegreesToRadians(ExecuteRearAngle * Rise * (1.0f - Engulf)));

	FTransform Before = Pose[Head];
	Pose[Head].SetRotation((Aim * Rear * Before.GetRotation()).GetNormalized());
	CarryChildren(Skeleton, Pose, Head, Before);

	// the mouth hangs above and in front of the player's face while rearing, then comes down until their head is inside it
	const FVector Above = VictimHead - ToVictim * ExecuteRearStandOff + FVector(0.0f, 0.0f, ExecuteRearHeight);
	const FVector BiteAt = VictimHead + FVector(0.0f, 0.0f, ExecuteBiteHeight);
	const FVector Target = FMath::Lerp(Above, BiteAt, Engulf * ExecuteMouthReach) - FVector(0.0f, 0.0f, ExecuteBiteLunge * Snap);
	const FVector MouthNow = Pose.IsValidIndex(Mouth) ? Pose[Mouth].GetLocation() : Pose[Head].GetLocation();
	// the head only leans in so far; the player being pulled in to the body closes the rest of the gap
	const FVector Reach = (Target - MouthNow).GetClampedToMaxSize(ExecuteMaxHeadReach) * Rise;

	// the neck takes half of the stretch so the head doesn't come away from it
	const int32 Neck = Skeleton.GetParentIndex(Head);

	if (Pose.IsValidIndex(Neck))
	{
		Before = Pose[Neck];
		Pose[Neck].AddToTranslation(Reach * 0.5f);
		CarryChildren(Skeleton, Pose, Neck, Before);
		Before = Pose[Head];
		Pose[Head].AddToTranslation(Reach * 0.5f);
		CarryChildren(Skeleton, Pose, Head, Before);
	}
	else
	{
		Before = Pose[Head];
		Pose[Head].AddToTranslation(Reach);
		CarryChildren(Skeleton, Pose, Head, Before);
	}

	// gape wide while rearing and closing over, then bite down once
	if (Pose.IsValidIndex(Jaw))
	{
		const float Gape = Open * Rise;
		const FTransform JawBefore = Pose[Jaw];
		Pose[Jaw] = FTransform(FQuat(FVector::XAxisVector, -FMath::DegreesToRadians(ExecuteJawOpen * Gape))) * JawBefore;
		const FTransform JawMove = JawBefore.Inverse() * Pose[Jaw];

		for (const FName& Bone : TongueBones)
		{
			const int32 Index = Body->GetBoneIndex(Bone);

			if (Pose.IsValidIndex(Index))
			{
				Pose[Index] = Pose[Index] * JawMove;
			}
		}
	}

	if (ExecuteFaceLight)
	{
		ExecuteFaceLight->SetWorldLocation(GetMouthLocation() + GetActorForwardVector() * 35.0f - FVector(0.0f, 0.0f, 10.0f));
	}
}

float AMonsterBase::SetupLookalike(TSubclassOf<AMonsterBase> Class, USkeletalMeshComponent* Target)
{
	const AMonsterBase* Default = Class ? Class->GetDefaultObject<AMonsterBase>() : nullptr;
	USkeletalMesh* Body = Default ? Default->GetMesh()->GetSkeletalMeshAsset() : nullptr;
	if (!Body || !Target) return -1.0f;
	// 실제 괴물이 OnConstruction에서 하는 것처럼 몸 크기와 발 위치를 맞춥니다
	const float HalfHeight = Default->BaseCapsuleHalfHeight * Default->BodyScale;
	Target->SetSkeletalMeshAsset(Body);
	for (int32 Index = 0; Index < Default->GetMesh()->GetNumMaterials(); ++Index) Target->SetMaterial(Index, Default->GetMesh()->GetMaterial(Index));
	Target->SetRelativeLocationAndRotation(FVector(0.0f, 0.0f, -HalfHeight), Default->GetMesh()->GetRelativeRotation());
	Target->SetRelativeScale3D(FVector(Default->BodyScale));
	if (UAnimSequence* Pose = Default->IdleAnimation ? Default->IdleAnimation.Get() : Default->MoveAnimation.Get()) Target->PlayAnimation(Pose, true);
	return HalfHeight;
}

void AMonsterBase::SetBaseCapsuleSize(float Radius, float HalfHeight)
{
	BaseCapsuleRadius = Radius;
	BaseCapsuleHalfHeight = HalfHeight;
	GetCapsuleComponent()->InitCapsuleSize(Radius, HalfHeight);
}

void AMonsterBase::StartHitReact()
{
	if (!HasAuthority() || !HitReactAnimation)
	{
		return;
	}

	++HitReactCount;
	OnRep_HitReactCount();
}

void AMonsterBase::UpdateHitStep()
{
	// 맞는 모션의 뒷걸음에 맞춰 맞은 반대쪽으로 물러납니다. 벽에 막히면 거기서 멈춥니다
	if (!HasAuthority() || HitStepBack <= 0.0f || HitStepped >= HitStepBack || HitStepDirection.IsNearlyZero() || !IsHitReacting()) return;
	const float Since = GetWorld()->GetTimeSeconds() - HitReactStartTime;
	const float Want = HitStepBack * FMath::SmoothStep(HitStepDelay, HitStepDelay + HitStepTime, Since);
	if (Want <= HitStepped) return;
	FHitResult Blocked;
	AddActorWorldOffset(HitStepDirection * (Want - HitStepped), true, &Blocked);
	HitStepped = Blocked.bBlockingHit ? HitStepBack : Want;
}

void AMonsterBase::TestExecute(APawn* Victim)
{
#if !UE_BUILD_SHIPPING
	if (HasAuthority() && Victim && !ExecuteVictim && !bDead) StartExecution(Victim);
#endif
}

void AMonsterBase::TestShowHitReactionAt(float Since)
{
	const float Now = GetWorld()->GetTimeSeconds();
	// 맞은 뒤 바뀐 동작으로 넘어가는 섞기도 같이 감아 둡니다. 시간을 멈춰 놓으면 섞기가 끝나지 않아 맞기 전 자세로 남습니다
	CurrentBlendTime = HitReactBlendInTime;
	BlendStartTime = Now - Since - CurrentBlendTime;
	if (HitReactStartTime > -100.0f)
	{
		HitReactStartTime = Now - Since;
		if (PlayingAnimation && PlayingAnimation == HitReactAnimation) GetMesh()->SetPosition(Since * HitReactRate, false);
	}
}

void AMonsterBase::OnRep_HitReactCount()
{
	HitReactStartTime = GetWorld()->GetTimeSeconds();
	bRestartHitReact = true;
	// 움찔할 때 모든 컴퓨터에서 짧게 신음합니다
	PlayMonsterSound(HitSound, HurtSoundRadius, 1.0f, ExecuteMouthBone, 0.05f);
}

void AMonsterBase::OnRep_AttackCount()
{
	PlayAttackAnimation();
}

void AMonsterBase::PlayAttackAnimation()
{
	// the swing is heard on every machine as it starts, hit or miss
	PlayMonsterSound(AttackSound, AttackSoundRadius, 1.0f, HeadBone, 0.05f);

	if (!AttackAnimation || !GetMesh()->GetSkeletalMeshAsset() || GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

	// start early enough that the swing reaches the front just as the windup ends and the damage lands.
	// It plays on the hidden copy; the legs of the real body keep whatever they were doing
	const float Start = FMath::Max(AttackAnimationHitTime - AttackWindup * AttackAnimationRate, 0.0f);
	bSwinging = true;
	AttackAnimationStartTime = GetWorld()->GetTimeSeconds();

	// the whole body plays it from UpdateMoveAnimation instead, so the hidden copy is not needed
	if (bFullBodyAttackAnimation)
	{
		return;
	}

	SwingPoseMesh->PlayAnimation(AttackAnimation, false);
	SwingPoseMesh->SetPosition(Start, false);
	SwingPoseMesh->SetPlayRate(AttackAnimationRate);

	// the copy sleeps between swings. Take up the first pose now, so the body never blends towards the end of the last swing
	SwingPoseMesh->SetComponentTickEnabled(true);
	SwingPoseMesh->TickAnimation(0.0f, false);
	SwingPoseMesh->RefreshBoneTransforms();
}

bool AMonsterBase::CanSwingBack() const
{
	return bSwingBackWhenHit && !bDead && !ExecuteVictim && (State == EMonsterState::Wander || State == EMonsterState::Linger);
}

bool AMonsterBase::TrySwingBack()
{
	if (!HasAuthority() || SwingBackAim.IsZero()) return false;
	const FVector Aim = SwingBackAim;
	SwingBackAim = FVector::ZeroVector;
	// 되받아치던 중에 맞았으면 상태가 Attack으로 남아 있습니다. 그 밖에는 아직 배회 중일 때만 휘두릅니다
	if (bDead || bAttacking || ExecuteVictim || (State != EMonsterState::Attack && !CanSwingBack())) return false;
	// 맞고 밀려난 기세가 남아 있으면 그쪽으로 덤벼 버립니다. 멈춘 채로 때린 쪽을 향해 휘두르게 합니다
	GetCharacterMovement()->Velocity = FVector(0.0f, 0.0f, GetVelocity().Z);
	// 지난 공격의 쿨다운과 상관없이 바로 휘두릅니다
	LastAttackStartTime = -100.0f;
	StartAttack(Aim);
	if (!bAttacking) return false;
	bSwingingBack = true;
	UE_LOG(LogDimhallow, Log, TEXT("[Monster][Server] %s swings back towards (%.0f, %.0f)"), *GetName(), Aim.X, Aim.Y);
	return true;
}

void AMonsterBase::CancelAttack()
{
	bSwingingBack = false;
	bAttacking = false;
	AttackStartLocation = FVector::ZeroVector;
	if (HasAuthority() && ExecuteVictim) ReleaseExecution();

	GetWorld()->GetTimerManager().ClearTimer(AttackTimer);
}

void AMonsterBase::DealAttackDamage()
{
	if (!HasAuthority() || !ARoundState::IsPlaying(GetWorld())) { CancelAttack(); return; }
	// damage every pawn with health in the arc in front. The attack plays out even if nobody is there
	TArray<FOverlapResult> Overlaps;
	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(MonsterAttack), false, this);

	// the swing sweeps the whole way we ran since it started: running at the chase speed we can pass the player
	// before the hit lands, and checking only where we ended up then missed someone we went straight through
	const FVector SweepStart = AttackStartLocation.IsZero() ? GetActorLocation() : AttackStartLocation;
	const FVector SweepEnd = GetActorLocation();
	const float SweepLength = FVector::Dist2D(SweepStart, SweepEnd);
	const int32 SweepSteps = FMath::Clamp(FMath::CeilToInt(SweepLength / 50.0f), 1, 40);
	GetWorld()->OverlapMultiByObjectType(Overlaps, (SweepStart + SweepEnd) * 0.5f, FQuat::Identity, FCollisionObjectQueryParams(ECC_Pawn),
		FCollisionShape::MakeSphere(AttackHitRadius + FVector::Dist(SweepStart, SweepEnd) * 0.5f), QueryParams);

	// let every player see the attack land
	MulticastAttackLanded(AttackDirection);

	const float MinDot = FMath::Cos(FMath::DegreesToRadians(AttackHitHalfAngle));

	TSet<AActor*> DamagedActors;
	APawn* ClosestVictim = nullptr;
	float ClosestDistance = TNumericLimits<float>::Max();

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

		// only hit what's inside the arc, seen from anywhere along the way we ran. Anything standing right on top of us
		// has no direction, so it always counts
		bool bInArc = false;

		for (int32 Step = 0; Step <= SweepSteps && !bInArc; ++Step)
		{
			const FVector From = FMath::Lerp(SweepStart, SweepEnd, static_cast<float>(Step) / SweepSteps);
			const FVector Offset = HitActor->GetActorLocation() - From;
			const FVector ToTarget = Offset.GetSafeNormal2D();
			bInArc = Offset.SizeSquared2D() <= FMath::Square(AttackHitRadius + HitActor->GetSimpleCollisionRadius())
				&& (ToTarget.IsNearlyZero() || FVector::DotProduct(AttackDirection, ToTarget) >= MinDot);
		}

		if (!bInArc)
		{
			continue;
		}

        const auto* Player = Cast<ADimhallowCharacter>(HitActor);
        if (Player && !Player->CanPlay()) continue;
        // Overlap checks alone can hit a player through a wall. Check obstruction at impact time.
        FHitResult Obstruction;
        FCollisionQueryParams VisibilityParams(SCENE_QUERY_STAT(MonsterAttackOcclusion), false, this);
        VisibilityParams.AddIgnoredActor(HitActor);
        if (GetWorld()->LineTraceSingleByChannel(Obstruction, GetPawnViewLocation(), HitActor->GetActorLocation(), ECC_Visibility, VisibilityParams)) continue;
		DamagedActors.Add(HitActor);

		// with an execution, the closest player caught is grabbed and nobody else is hurt
		if (ExecuteAnimation && Player)
		{
			if (Player->IsGrabProtected()) continue;
			// 한 대 버틸 체력이 남아 있으면 처형하지 않고 공격력만큼 피해만 줍니다. 0이 되는 한 대에서 처형합니다
			const UHealthComponent* PlayerHealth = Player->FindComponentByClass<UHealthComponent>();
			if (PlayerHealth && PlayerHealth->GetCurrentHealth() > AttackDamage)
			{
				UGameplayStatics::ApplyDamage(HitActor, AttackDamage, GetController(), this, UDamageType::StaticClass());
				continue;
			}
			const float Distance = FVector::DistSquared(Player->GetActorLocation(), GetActorLocation());
			if (Distance < ClosestDistance) { ClosestDistance = Distance; ClosestVictim = const_cast<ADimhallowCharacter*>(Player); }
			continue;
		}

		// a monster that takes players rather than hurting them deals with this one itself
		if (Player && TakeAttackVictim(const_cast<ADimhallowCharacter*>(Player)))
		{
			continue;
		}

		UGameplayStatics::ApplyDamage(HitActor, AttackDamage, GetController(), this, UDamageType::StaticClass());
	}

	if (ClosestVictim)
	{
		StartExecution(ClosestVictim);
		return;
	}

	// take in the surroundings again half way through the swing; the cooldown alone keeps the next swing back
	GetWorld()->GetTimerManager().SetTimer(AttackTimer, this, &AMonsterBase::FinishAttack, FMath::Max(AttackResumeDelay - AttackWindup, KINDA_SMALL_NUMBER), false);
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
	AttackStartLocation = FVector::ZeroVector;

	// 맞아서 되받아친 한 번이었으면 쫓지 않고 다시 배회로 돌아갑니다. 그 뒤로는 평소처럼 보고 듣고 판단합니다
	if (bSwingingBack)
	{
		bSwingingBack = false;
		if (State == EMonsterState::Attack) SetState(EMonsterState::Wander);
		UE_LOG(LogDimhallow, Log, TEXT("[Monster][Server] %s swung back and goes back to wandering"), *GetName());
	}

	// decide what to do next only while the round is active
	UpdateStateIfPlaying();
}

AAIController* AMonsterBase::GetAIController() const
{
	return Cast<AAIController>(GetController());
}

void AMonsterBase::UpdateStateIfPlaying()
{
    if (!HasAuthority() || bDead) return;
    // 모든 플레이어에게서 멀리 떨어져 한가롭게 돌아다니는 괴물은 덜 자주 생각합니다
    const double Now = GetWorld()->GetTimeSeconds();
    if (LastThinkTime >= 0.0 && Now - LastThinkTime < FarThinkInterval && IsCalmAndFar()) return;
    LastThinkTime = Now;
    TRACE_CPUPROFILER_EVENT_SCOPE(MB_Think);
    // 맞아서 멈칫하는 동안은 아무것도 하지 않습니다
    if (IsStunned()) { StopMove(); return; }
    UpdateDoorwaySqueeze();
    if (!ARoundState::IsPlaying(GetWorld())) { StopKnocking(); CancelAttack(); StopMove(); SwingBackAim = FVector::ZeroVector; return; }
    // 배회하다 맞았으면 멈칫이 끝나자마자 맞은 쪽으로 한 번 휘두릅니다
    if (TrySwingBack()) return;
    if (HandleDoor()) return;
    UpdateState();
}

bool AMonsterBase::CanWitnessDoor(const FVector& DoorCentre, const AActor* Door) const
{
	return IsHunting() && CanSeePoint(DoorCentre, Door, true);
}

ADoorActor* AMonsterBase::FindBlockingDoor() const
{
	const AAIController* AI = GetAIController();
	const UPathFollowingComponent* Path = AI ? AI->GetPathFollowingComponent() : nullptr;
	if (!Path || !bHasMoveGoal || Path->GetStatus() != EPathFollowingStatus::Moving) return nullptr;
	const FVector Start = GetActorLocation();
	const FVector Ahead = (Path->GetCurrentTargetLocation() - Start).GetSafeNormal2D();
	const FVector End = Start + Ahead * (GetCapsuleComponent()->GetScaledCapsuleRadius() + 90.0f);
	for (TActorIterator<ADoorActor> It(GetWorld()); It; ++It)
	{
		if (FVector::DistSquared2D(It->GetDoorCentre(), Start) >= FMath::Square(600.0f)) continue;
		// 닫힌 문, 그리고 열려 있어도 몸보다 낮은 건물의 문간은 앞을 막습니다
		if (It->IsClosed() ? It->BlocksSegment(Start, End) : IsTooTallFor(*It) && It->CrossesDoorway(Start, End)) return *It;
	}
	return nullptr;
}

bool AMonsterBase::IsTooTallFor(const ADoorActor* Door) const
{
	const float Clearance = Door ? Door->GetInsideClearance() : 0.0f;
	return Clearance > 0.0f && BaseCapsuleHalfHeight * BodyScale * 2.0f + DoorInsideHeadroom > Clearance;
}

bool AMonsterBase::HasRoomToExecute(const APawn* Victim, FVector* OutStand) const
{
	// 문간이나 낮은 천장 밑에서 웅크린 채로는 처형하지 않습니다
	if (!SqueezeSize.IsZero() || !Victim) return false;
	UWorld* World = GetWorld();
	FCollisionQueryParams Params(SCENE_QUERY_STAT(ExecuteRoom), true, this);
	Params.AddIgnoredActor(Victim);
	const float HalfHeight = GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const UCapsuleComponent* VictimBody = Cast<UCapsuleComponent>(Victim->GetRootComponent());
	const FCollisionShape VictimShape = VictimBody ? VictimBody->GetCollisionShape() : FCollisionShape::MakeCapsule(34.0f, 88.0f);

	// 땅은 막힌 것으로 보지 않습니다. 조금만 오르막이어도 발이 땅에 몇 cm 걸리기 때문입니다
	auto IsBlocked = [&](const FVector& At, const FCollisionShape& Shape)
	{
		FCollisionQueryParams Simple = Params;
		Simple.bTraceComplex = false;
		TArray<FOverlapResult> Blocks;
		World->OverlapMultiByChannel(Blocks, At, FQuat::Identity, ECC_Pawn, Shape, Simple);
		for (const FOverlapResult& Block : Blocks)
			if (Block.bBlockingHit && !(Block.GetComponent() && Block.GetComponent()->IsA<ULandscapeHeightfieldCollisionComponent>())) return true;
		return false;
	};

	// 선 자리에서 다 펴고 선 키에 처형 동작으로 머리를 드는 만큼 위가 비어 있고, 붙잡은 사람을 놓을 앞자리가 막히지 않아야 합니다
	auto CanExecuteFrom = [&](const FVector& Stand)
	{
		const FVector Feet = Stand - FVector(0.0f, 0.0f, HalfHeight);
		FHitResult Hit;
		if (World->LineTraceSingleByObjectType(Hit, Feet + FVector(0.0f, 0.0f, 30.0f), Feet + FVector(0.0f, 0.0f, HalfHeight * 2.0f + ExecuteHeadroom),
			FCollisionObjectQueryParams(ECC_WorldStatic), Params)) return false;
		const FVector Facing = (Victim->GetActorLocation() - Stand).GetSafeNormal2D();
		if (Facing.IsNearlyZero()) return true;
		FVector Hold = Stand + Facing * ExecuteHoldDistance;
		Hold.Z = Victim->GetActorLocation().Z;
		return !IsBlocked(Hold, VictimShape) && !World->LineTraceTestByChannel(Stand, Hold, ECC_Visibility, Params);
	};

	if (OutStand) *OutStand = GetActorLocation();
	if (CanExecuteFrom(GetActorLocation())) return true;

	// 앞자리가 막혀도 붙잡힌 사람이 선 자리는 비어 있으니, 그 자리가 앞자리가 되게 반 걸음 물러설 수 있으면 그렇게 합니다
	const FVector Facing = (Victim->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
	if (!OutStand || Facing.IsNearlyZero()) return false;
	FVector Stand = Victim->GetActorLocation() - Facing * ExecuteHoldDistance;
	Stand.Z = GetActorLocation().Z;
	if (FVector::Dist2D(Stand, GetActorLocation()) > ExecuteHoldDistance || IsBlocked(Stand, GetCapsuleComponent()->GetCollisionShape())
		|| World->LineTraceTestByChannel(GetActorLocation(), Stand, ECC_Visibility, Params) || !CanExecuteFrom(Stand)) return false;
	*OutStand = Stand;
	return true;
}

void AMonsterBase::UpdateDoorwaySqueeze()
{
	// 캡슐은 반높이가 반지름보다 작을 수 없어서, 납작한 괴물(가면)은 실제로 쓰이는 크기로 봅니다
	const FVector2D Full(BaseCapsuleRadius * BodyScale, FMath::Max(BaseCapsuleRadius, BaseCapsuleHalfHeight) * BodyScale);
	const FVector2D Current = SqueezeSize.IsZero() ? Full : SqueezeSize;
	const FVector Here = GetActorLocation();

	// 가까이 있는 열리거나 부서진 문 가운데 몸이 안 들어가는 문틀에 맞춥니다. 여럿이면 가장 좁은 쪽에 맞춥니다.
	// 몸보다 낮은 건물의 문은 들어가지 않으므로 맞추지 않습니다
	FVector2D Size = Full;
	bool bNearBuilding = false;
	for (TActorIterator<ADoorActor> It(GetWorld()); It; ++It)
	{
		const float Distance = FVector::Dist2D(It->GetDoorCentre(), Here);
		if (Distance <= DoorCeilingCheckDistance && It->GetInsideClearance() > 0.0f) bNearBuilding = true;
		if (It->IsClosed() || Distance > DoorSqueezeDistance + Full.X || IsTooTallFor(*It)) continue;
		const FVector2D Half = It->GetDoorwayHalfSize() - FVector2D(DoorSqueezeMargin);
		Size.X = FMath::Min(Size.X, static_cast<float>(Half.X));
		Size.Y = FMath::Min(Size.Y, static_cast<float>(Half.Y));
	}

	// 건물 안팎에서는 머리 위 천장에도 맞춥니다(오두막 처마 밑 같은 낮은 곳). 숲의 나뭇가지 밑에서는 보지 않습니다
	if (bNearBuilding)
	{
		const FVector Feet = Here - FVector(0.0f, 0.0f, Current.Y);
		FCollisionQueryParams Params(SCENE_QUERY_STAT(MonsterCeiling), true, this);
		FHitResult Hit;
		if (GetWorld()->LineTraceSingleByObjectType(Hit, Feet + FVector(0.0f, 0.0f, 30.0f), Feet + FVector(0.0f, 0.0f, Full.Y * 2.0f + 5.0f),
			FCollisionObjectQueryParams(ECC_WorldStatic), Params))
			Size.Y = FMath::Min(Size.Y, static_cast<float>((Hit.ImpactPoint.Z - Feet.Z - DoorSqueezeMargin) * 0.5f));
	}

	// 캡슐은 반높이가 반지름보다 작을 수 없고, 너무 납작해지지도 않게 합니다. 작은 차이로 자꾸 바뀌지 않게 5cm 단위로 맞춥니다
	// 원래 몸이 그보다 작은 괴물(가면)은 자기 크기를 그대로 둡니다
	Size.Y = FMath::Max(Size.Y, FMath::Min(30.0f, Full.Y));
	if (Size.Y < Full.Y) Size.Y = FMath::FloorToFloat(Size.Y / 5.0f) * 5.0f;
	Size.X = FMath::Min(Size.X, Size.Y);
	if (Size.Equals(Current, 2.0f)) return;

	// 커질 때는 그만큼 자리가 비어 있어야 합니다. 아직 문틀이나 천장에 걸리면 웅크린 채로 갑니다
	if (Size.X > Current.X + 1.0f || Size.Y > Current.Y + 1.0f)
	{
		const FVector Raised = Here + FVector(0.0f, 0.0f, Size.Y - Current.Y);
		FCollisionQueryParams Params(SCENE_QUERY_STAT(MonsterUnsqueeze), false, this);
		if (GetWorld()->OverlapBlockingTestByChannel(Raised, FQuat::Identity, GetCapsuleComponent()->GetCollisionObjectType(),
			FCollisionShape::MakeCapsule(Size.X, Size.Y), Params, GetCapsuleComponent()->GetCollisionResponseToChannels())) return;
	}

	const bool bWasSqueezed = !SqueezeSize.IsZero();
	SqueezeSize = Size.Equals(Full, 0.5f) ? FVector2D::ZeroVector : Size;
	ApplySqueeze();
	// 발은 그 자리에 두고 몸의 가운데만 내리거나 올립니다. 위치는 서버가 정하고 다른 컴퓨터로 복제됩니다
	SetActorLocation(Here + FVector(0.0f, 0.0f, GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight() - Current.Y));
	if (bWasSqueezed != !SqueezeSize.IsZero())
		UE_LOG(LogDimhallow, Log, TEXT("[Door][Server] %s %s (radius %.0f, half height %.0f)"), *GetName(),
			bWasSqueezed ? TEXT("stands up again") : TEXT("squeezes in"), GetCapsuleComponent()->GetUnscaledCapsuleRadius(), GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight());
}

void AMonsterBase::OnRep_SqueezeSize()
{
	ApplySqueeze();
}

void AMonsterBase::ApplyDuckPose(TArray<FTransform>& Pose)
{
	USkeletalMeshComponent* Body = GetMesh();
	const int32 Head = HeadBone.IsNone() ? INDEX_NONE : Body->GetBoneIndex(HeadBone);
	if (DuckDrop < 1.0f || !Pose.IsValidIndex(Head) || !Body->GetSkeletalMeshAsset()) return;
	const FReferenceSkeleton& Skeleton = Body->GetSkeletalMeshAsset()->GetRefSkeleton();

	// 머리에서 몸통을 따라 내려가 허리쯤(머리 높이의 절반 아래)에 있는 뼈를 축으로 앞으로 숙입니다
	const float HeadHeight = Pose[Head].GetLocation().Z;
	int32 Waist = Skeleton.GetParentIndex(Head);
	while (Pose.IsValidIndex(Waist) && Pose[Waist].GetLocation().Z > HeadHeight * 0.55f && Skeleton.GetParentIndex(Waist) != INDEX_NONE)
		Waist = Skeleton.GetParentIndex(Waist);
	if (!Pose.IsValidIndex(Waist)) return;

	// 몸이 보는 쪽을 앞으로 삼아, 머리가 필요한 만큼 내려가는 가장 작은 각도를 찾습니다. 뼈 자세는 몸 크기를 곱하기 전 값입니다
	const FVector Forward = Body->GetComponentTransform().InverseTransformVectorNoScale(GetActorForwardVector()).GetSafeNormal2D();
	const FVector Axis = FVector::CrossProduct(FVector::UpVector, Forward).GetSafeNormal();
	if (Axis.IsNearlyZero()) return;
	const FVector Reach = Pose[Head].GetLocation() - Pose[Waist].GetLocation();
	const float Drop = DuckDrop / FMath::Max(Body->GetComponentScale().Z, KINDA_SMALL_NUMBER);
	float Angle = 0.0f;
	while (Angle < 80.0f && Reach.Z - FQuat(Axis, FMath::DegreesToRadians(Angle)).RotateVector(Reach).Z < Drop) Angle += 2.0f;
	TurnBone(Skeleton, Pose, Waist, FQuat(Axis, FMath::DegreesToRadians(Angle)));
}

void AMonsterBase::ApplySqueeze()
{
	const FVector2D Size = SqueezeSize.IsZero() ? FVector2D(BaseCapsuleRadius * BodyScale, BaseCapsuleHalfHeight * BodyScale) : SqueezeSize;
	GetCapsuleComponent()->SetCapsuleSize(Size.X, Size.Y);
	// 몸은 줄이지 않고 캡슐 바닥에 발을 맞춥니다. 다른 컴퓨터의 움직임 보정도 이 높이를 기준으로 하게 알려 줍니다
	const FVector MeshLocation(GetMesh()->GetRelativeLocation().X, GetMesh()->GetRelativeLocation().Y, -Size.Y);
	GetMesh()->SetRelativeLocation(MeshLocation);
	CacheInitialMeshOffset(MeshLocation, GetMesh()->GetRelativeRotation());
}

bool AMonsterBase::GoKnockOnDoorInto(const FVector& Goal)
{
	ADoorActor* Door = CanBreakDoors() && !IgnoresDoors() ? FindDoorInto(Goal) : nullptr;
	if (!Door || IsTooTallFor(Door)) return false;
	UE_LOG(LogDimhallow, Log, TEXT("[Door][Server] %s heads for %s, something is behind it"), *GetName(), *Door->GetName());
	OnDoorShut(Door);
	return true;
}

ADoorActor* AMonsterBase::FindDoorInto(const FVector& Goal) const
{
	// 목표 쪽에서 문까지 트여 있고(같은 방) 괴물은 문 반대편에 있는, 닫힌 문 가운데 목표에서 가장 가까운 문입니다.
	// 길찾기로 보지 않으므로 문틀이 좁아 길이 실내로 이어지지 않는 건물(훈제실)도 찾습니다
	ADoorActor* Best = nullptr;
	float BestDistance = DoorNoticeRadius;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(MonsterDoorInto), true, this);
	const FCollisionObjectQueryParams Static(ECC_WorldStatic);
	for (TActorIterator<ADoorActor> It(GetWorld()); It; ++It)
	{
		if (!It->IsClosed()) continue;
		const FVector Centre = It->GetDoorCentre();
		const FVector Normal = It->GetDoorNormal();
		const float Distance = FVector::Dist(Goal, Centre);
		const float GoalSide = FVector::DotProduct(Goal - Centre, Normal);
		if (Distance >= BestDistance || GoalSide * FVector::DotProduct(GetActorLocation() - Centre, Normal) >= 0.0f) continue;
		FHitResult Hit;
		if (GetWorld()->LineTraceSingleByObjectType(Hit, Goal, Centre + Normal * FMath::Sign(GoalSide) * 30.0f, Static, Params)) continue;
		Best = *It;
		BestDistance = Distance;
	}
	return Best;
}
bool AMonsterBase::HandleDoor()
{
	const float Now = GetWorld()->GetTimeSeconds();
	if (IgnoresDoors() || bAttacking || ExecuteVictim)
	{
		StopKnocking();
		return false;
	}
	// 도망치는 중에는 두드리던 문도, 떠나던 문도 잊습니다. 그러지 않으면 총을 맞고도 계속 문을 두드립니다
	if (State == EMonsterState::Flee)
	{
		StopKnocking();
		DoorLeaveUntil = -1.0f;
	}

	// 눈앞에 사람이 보이면 문은 잊고 원래 하던 대로 쫓습니다
	TArray<APawn*> Visible;
	// 막 닫히는 문틈으로 보이는 사람은 세지 않습니다
	if ((KnockedDoor.IsValid() && Now - DoorSeenTime > 1.0f) || Now < DoorLeaveUntil) GetVisiblePlayers(Visible);
	if (Visible.Num() > 0)
	{
		StopKnocking();
		DoorLeaveUntil = -1.0f;
		return false;
	}

	if (Now < DoorLeaveUntil)
	{
		TickWanderAround(DoorLeavePoint, 800.0f);
		return true;
	}

	if (ADoorActor* Door = KnockedDoor.Get())
	{
		// 두드리는 사이 누가 열었거나 다른 괴물이 부쉈으면 하던 일을 이어 갑니다
		if (!Door->IsClosed())
		{
			StopKnocking();
			return false;
		}
		// 빛을 무서워하는 괴물은 빛을 받는 순간 문을 두고 도망칩니다(도망은 UpdateState가 맡습니다)
		if (BreaksDoorUnlessLit())
		{
			TArray<ULightSourceComponent*> Lights;
			GetLightsShiningOnMe(Lights);
			if (Lights.Num() > 0)
			{
				UE_LOG(LogDimhallow, Log, TEXT("[Door][Server] %s is driven off %s by light"), *GetName(), *Door->GetName());
				StopKnocking();
				return false;
			}
		}
		if (!bAtDoor)
		{
			const FVector Centre = Door->GetDoorCentre();
			const FVector Normal = Door->GetDoorNormal();
			const float Reach = GetCapsuleComponent()->GetScaledCapsuleRadius() + 60.0f;
			const float Side = FVector::DotProduct(GetActorLocation() - Centre, Normal) >= 0.0f ? 1.0f : -1.0f;
			if (FVector::DistSquared2D(GetActorLocation(), Centre) <= FMath::Square(Reach + 90.0f))
			{
				StartKnocking();
				return true;
			}
			FVector Goal = Centre + Normal * Side * Reach;
			ProjectToNav(Goal);
			SetState(EMonsterState::Chase);
			MoveToward(Goal, ChaseSpeed, 30.0f);
			if (Now - DoorSeenTime > DoorReachTime)
			{
				StopKnocking();
				GiveUpDoor(Door);
			}
			return true;
		}
		SetActorRotation(FRotator(0.0f, (Door->GetDoorCentre() - GetActorLocation()).Rotation().Yaw, 0.0f));
		// 빛을 무서워하는 괴물은 문 너머의 소리·빛으로 서두르지 않고 다 두드린 뒤 부숩니다
		if (!bDoorNoticed && !BreaksDoorUnlessLit()) bDoorNoticed = IsLightBehindDoor();
		if (Now >= NextKnockTime)
		{
			NextKnockTime = Now + DoorKnockInterval;
			if (bDoorNoticed && Now - KnockStartTime >= DoorMinHoldTime)
			{
				StopKnocking();
				Door->BreakOnServer(GetActorLocation());
				return false;
			}
			Door->MulticastKnock();
		}
		if (!bDoorNoticed && Now - KnockStartTime >= DoorKnockTime)
		{
			StopKnocking();
			// 빛을 무서워하는 괴물은 어둡고 조용하면 오히려 부수고 들어옵니다
			if (BreaksDoorUnlessLit())
			{
				Door->BreakOnServer(GetActorLocation());
				return false;
			}
			GiveUpDoor(Door);
		}
		return true;
	}

	ADoorActor* Door = FindBlockingDoor();
	if (!Door) return false;
	// 사람을 쫓거나 소리·빛을 따라가다 문에 막힌 괴물은 문 닫는 걸 못 봤어도 두드립니다. 그냥 돌아다니던 괴물은 닫힌 문을 지나칩니다
	if (!CanBreakDoors() || !IsHunting() || IsTooTallFor(Door))
	{
		GiveUpDoor(Door);
		return true;
	}
	KnockedDoor = Door;
	DoorSeenTime = Now;
	StartKnocking();
	return true;
}

void AMonsterBase::OnDoorShut(ADoorActor* Door)
{
	if (!HasAuthority() || !CanBreakDoors() || IgnoresDoors() || IsTooTallFor(Door)) return;
	StopKnocking();
	DoorLeaveUntil = -1.0f;
	KnockedDoor = Door;
	DoorSeenTime = GetWorld()->GetTimeSeconds();
}

void AMonsterBase::StartKnocking()
{
	StopMove();
	bAtDoor = true;
	KnockStartTime = GetWorld()->GetTimeSeconds();
	NextKnockTime = KnockStartTime;
	bDoorNoticed = false;
	if (USoundSourceSubsystem* Sounds = GetWorld()->GetSubsystem<USoundSourceSubsystem>())
		DoorSoundHandle = Sounds->OnSoundReported.AddUObject(this, &AMonsterBase::OnDoorSound);
	UE_LOG(LogDimhallow, Log, TEXT("[Door][Server] %s pounds on %s"), *GetName(), *GetNameSafe(KnockedDoor.Get()));
}

bool AMonsterBase::IsBehindDoor(const FVector& Point) const
{
	const ADoorActor* Door = KnockedDoor.Get();
	if (!Door) return false;
	const FVector Centre = Door->GetDoorCentre();
	const FVector Normal = Door->GetDoorNormal();
	return FVector::DistSquared(Point, Centre) <= FMath::Square(DoorNoticeRadius)
		&& FVector::DotProduct(Point - Centre, Normal) * FVector::DotProduct(GetActorLocation() - Centre, Normal) < 0.0f;
}

bool AMonsterBase::IsLightBehindDoor() const
{
	const ULightSourceSubsystem* Lights = GetWorld()->GetSubsystem<ULightSourceSubsystem>();
	if (!Lights) return false;
	for (const TWeakObjectPtr<ULightSourceComponent>& Light : Lights->GetLightSources())
	{
		// 건물에 원래 켜져 있는 등은 세지 않습니다. 사람이 가져온 손전등과 조명탄만 봅니다
		if (Light.IsValid() && Light->IsLightOn() && Cast<AItemBase>(Light->GetOwner()) && IsBehindDoor(Light->GetSourceLocation())) return true;
	}
	return false;
}

void AMonsterBase::OnDoorSound(const FMonsterSound& Sound)
{
	if (BreaksDoorUnlessLit()) return;
	if (Sound.Instigator.IsValid() && Sound.Instigator->IsA<AMonsterBase>()) return;
	if (IsBehindDoor(Sound.Location) && FVector::DistSquared(Sound.Location, GetActorLocation()) <= FMath::Square(Sound.Radius)) bDoorNoticed = true;
}

void AMonsterBase::StopKnocking()
{
	KnockedDoor.Reset();
	bAtDoor = false;
	if (!DoorSoundHandle.IsValid()) return;
	if (USoundSourceSubsystem* Sounds = GetWorld()->GetSubsystem<USoundSourceSubsystem>()) Sounds->OnSoundReported.Remove(DoorSoundHandle);
	DoorSoundHandle.Reset();
}

void AMonsterBase::GiveUpDoor(const ADoorActor* Door)
{
	SetState(EMonsterState::Wander);
	StopMove();
	bWanderMoving = false;
	NextWanderTime = 0.0f;
	const FVector Away = (GetActorLocation() - Door->GetDoorCentre()).GetSafeNormal2D();
	DoorLeavePoint = GetActorLocation() + Away * DoorGiveUpDistance;
	DoorLeaveUntil = GetWorld()->GetTimeSeconds() + DoorGiveUpTime;
	UE_LOG(LogDimhallow, Log, TEXT("[Door][Server] %s leaves %s alone"), *GetName(), *Door->GetName());
	OnGaveUpDoor();
}

// ---- 시체 끌기 ----

void AMonsterBase::UpdateCorpsePose()
{
	if (!CorpsePose) return;
	// 부모 조각부터 차례로 맞춥니다. 물리 조각이 없는 뼈(손가락, 중간 척추)는 부모를 따라 죽는 순간 모양 그대로 움직입니다
	const USkeletalMeshComponent* Body = GetMesh();
	for (const FBodyInstance* Part : Body->Bodies)
	{
		if (!Part) continue;
		FTransform Where = Part->GetUnrealWorldTransform();
		Where.SetScale3D(CorpsePoseScale);
		CorpsePose->SetBoneTransformByName(Body->GetBoneName(Part->InstanceBoneIndex), Where, EBoneSpaces::WorldSpace);
	}
}

FVector AMonsterBase::GetPartLocation(FName Bone) const
{
	// 물리 조각이 있으면 그 자리를 씁니다. 뼈대 배율이 큰 몸은 뼈 위치가 실제 몸과 어긋납니다
	if (const FBodyInstance* Part = GetMesh()->GetBodyInstance(Bone)) if (GetMesh()->IsSimulatingPhysics()) return Part->GetUnrealWorldTransform().GetLocation();
	return GetMesh()->GetBoneLocation(Bone);
}

void AMonsterBase::RemoveCorpseFloor()
{
	if (!CorpseFloor) return;
	CorpseFloor->DestroyComponent();
	CorpseFloor = nullptr;
}

void AMonsterBase::UpdateCorpseFloor()
{
	if (!CorpseFloor) return;
	// 시체 가운데 바로 밑 땅 높이에 판 윗면을 맞춥니다. 끌려가는 동안에도 따라갑니다
	const FVector Over = GetCorpseLocation();
	FHitResult Ground;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(CorpseFloor), false, this);
	FCollisionObjectQueryParams Objects(ECC_WorldStatic);
	if (GetWorld()->LineTraceSingleByObjectType(Ground, Over + FVector(0.0f, 0.0f, 150.0f), Over - FVector(0.0f, 0.0f, 400.0f), Objects, Params))
		CorpseFloor->SetWorldLocation(Ground.ImpactPoint - FVector(0.0f, 0.0f, 10.0f));
}

FName AMonsterBase::GetCorpseBone() const
{
	if (!DragBone.IsNone()) return DragBone;
	const USkeletalMeshComponent* Body = GetMesh();
	for (const FBodyInstance* Bone : Body->Bodies)
		if (Bone) return Body->GetBoneName(Bone->InstanceBoneIndex);
	return NAME_None;
}

FVector AMonsterBase::GetCorpseLocation() const
{
	const FName Bone = GetCorpseBone();
	return GetMesh()->IsSimulatingPhysics() && !Bone.IsNone() ? GetPartLocation(Bone) : GetActorLocation();
}

float AMonsterBase::GetDistanceToCorpse(const FVector& Point) const
{
	const USkeletalMeshComponent* Body = GetMesh();
	if (!Body->IsSimulatingPhysics()) return FVector::Dist(Point, GetActorLocation());
	float Best = TNumericLimits<float>::Max();
	for (const FBodyInstance* Bone : Body->Bodies)
		if (Bone) Best = FMath::Min(Best, FVector::Dist(Point, Bone->GetUnrealWorldTransform().GetLocation()));
	return Best;
}

bool AMonsterBase::CanBeSoldAsCorpse() const
{
	if (!bDead || bCorpseSold || CorpseValue <= 0) return false;
	// 방장이 로비 모니터에서 전리품을 고른 방에서는 시체를 끌거나 팔 수 없습니다
	const ARoomBank* Room = ARoomBank::Find(this);
	return !Room || !Room->AreMonsterDropsOn();
}

FText AMonsterBase::GetInteractionText_Implementation() const
{
	if (!CanBeSoldAsCorpse()) return FText::GetEmpty();
	const ADimhallowCharacter* Local = Cast<ADimhallowCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	if (Local && DragPuller == Local) return NSLOCTEXT("Monster", "CorpseLetGo", "놓기");
	if (Local && DragHelpers.Contains(Local)) return NSLOCTEXT("Monster", "CorpseStopHelping", "그만 거들기");
	if (DragPuller) return NSLOCTEXT("Monster", "CorpseHelp", "같이 끌기");
	return FText::Format(NSLOCTEXT("Monster", "CorpseDrag", "시체 끌기 (${0})"), FText::AsNumber(CorpseValue));
}

bool AMonsterBase::HandleDragRequest(ADimhallowCharacter* Player)
{
	if (!HasAuthority() || !CanBeSoldAsCorpse() || !IsValid(Player) || !Player->CanPlay() || Player->IsDowned()) return false;

	// 끌던 사람이 놓으면 거들던 사람이 이어서 끕니다
	if (DragPuller == Player)
	{
		Player->SetDraggingCorpse(nullptr);
		DragPuller = DragHelpers.Num() > 0 ? DragHelpers[0].Get() : nullptr;
		if (DragHelpers.Num() > 0) DragHelpers.RemoveAt(0);
		if (!DragPuller) DragBone = NAME_None;
		ForceNetUpdate();
		return true;
	}
	if (DragHelpers.Contains(Player))
	{
		DragHelpers.Remove(Player);
		Player->SetDraggingCorpse(nullptr);
		ForceNetUpdate();
		return true;
	}
	// 큰 몸은 잡은 부위가 멀리 있을 수 있어서 가장 가까운 부위까지의 거리로 봅니다
	if (GetDistanceToCorpse(Player->GetActorLocation()) > DragGrabDistance)
	{
		UE_LOG(LogDimhallow, Log, TEXT("[Corpse][Server] %s is too far from %s to grab it"), *Player->GetName(), *GetName());
		return false;
	}
	// 다른 시체를 끌던 사람은 그걸 먼저 놓습니다
	if (AMonsterBase* Other = Player->GetDraggingCorpse())
		if (Other != this) Other->HandleDragRequest(Player);

	if (DragPuller)
	{
		if (DragHelpers.Num() >= MaxDragHelpers) return false;
		DragHelpers.Add(Player);
		Player->SetDraggingCorpse(this);
		UE_LOG(LogDimhallow, Log, TEXT("[Corpse][Server] %s helps drag %s (%d helping)"), *Player->GetName(), *GetName(), DragHelpers.Num());
		ForceNetUpdate();
		return true;
	}

	// 처음 잡는 사람: 아직 굳어 있는 몸(죽는 동작을 한 몸)은 이제 힘을 빼고, 가장 가까운 부위를 잡습니다
	StartRagdoll();
	DragBone = NAME_None;
	if (GetMesh()->IsSimulatingPhysics())
	{
		float Best = TNumericLimits<float>::Max();
		for (const FBodyInstance* Bone : GetMesh()->Bodies)
		{
			if (!Bone) continue;
			const FName Name = GetMesh()->GetBoneName(Bone->InstanceBoneIndex);
			const float Dist = FVector::DistSquared(GetPartLocation(Name), Player->GetActorLocation());
			if (Dist < Best) { Best = Dist; DragBone = Name; }
		}
	}
	DragPuller = Player;
	Player->SetDraggingCorpse(this);
	UE_LOG(LogDimhallow, Log, TEXT("[Corpse][Server] %s grabbed %s by %s"), *Player->GetName(), *GetName(), *DragBone.ToString());
	ForceNetUpdate();
	return true;
}

void AMonsterBase::ReleaseDrag()
{
	if (!HasAuthority()) return;
	if (DragPuller) DragPuller->SetDraggingCorpse(nullptr);
	for (ADimhallowCharacter* Helper : DragHelpers) if (Helper) Helper->SetDraggingCorpse(nullptr);
	DragPuller = nullptr;
	DragHelpers.Reset();
	DragBone = NAME_None;
	ForceNetUpdate();
}

float AMonsterBase::GetDragMoveSpeed() const
{
	return FMath::Min(DragMoveSpeed + DragHelperSpeedBonus * DragHelpers.Num(), DragMaxMoveSpeed);
}

void AMonsterBase::MarkCorpseSold()
{
	if (!HasAuthority() || bCorpseSold) return;
	ReleaseDrag();
	bCorpseSold = true;
	UE_LOG(LogDimhallow, Log, TEXT("[Corpse][Server] %s sold for %d"), *GetName(), CorpseValue);
	Destroy();
}

void AMonsterBase::TickCorpse(float DeltaTime)
{
	if (bCorpseSold) return;
	UpdateCorpseFloor();
	UpdateCorpsePose();
	USkeletalMeshComponent* Body = GetMesh();
	// 서버에서 잡는 순간 힘이 빠진 몸(죽는 동작을 하던 몸)은 다른 컴퓨터에서도 힘을 뺍니다
	if (DragPuller && !Body->IsSimulatingPhysics()) StartRagdoll();
	const bool bLimp = Body->IsSimulatingPhysics();
	const FName Bone = GetCorpseBone();

	if (HasAuthority())
	{
		// 끄는 사람이 쓰러지거나 나가거나 너무 멀어지면 손을 놓칩니다. 멀리 떨어진 사람은 그만 거듭니다
		const auto Gone = [this](const ADimhallowCharacter* Player)
		{
			return !IsValid(Player) || !Player->CanPlay() || Player->IsDowned()
				|| GetDistanceToCorpse(Player->GetActorLocation()) > DragBreakDistance;
		};
		for (int32 Index = DragHelpers.Num() - 1; Index >= 0; --Index)
			if (Gone(DragHelpers[Index]))
			{
				if (IsValid(DragHelpers[Index])) DragHelpers[Index]->SetDraggingCorpse(nullptr);
				UE_LOG(LogDimhallow, Log, TEXT("[Corpse][Server] %s walked away from %s and stopped helping"), *GetNameSafe(DragHelpers[Index]), *GetName());
				DragHelpers.RemoveAt(Index);
				ForceNetUpdate();
			}
		if (DragPuller && Gone(DragPuller))
		{
			UE_LOG(LogDimhallow, Log, TEXT("[Corpse][Server] %s slipped out of %s's hands"), *GetName(), *GetNameSafe(DragPuller));
			ReleaseDrag();
		}
		const FVector Where = GetCorpseLocation();
		if (FVector::DistSquared(Where, CorpseAnchor) > 25.0f) CorpseAnchor = Where;
	}

	// 끌려가는 곳: 끄는 사람 바로 뒤 발치. 모든 컴퓨터가 복제된 끄는 사람 위치로 같은 곳을 계산합니다
	FVector Target;
	bool bPull = false;
	if (DragPuller)
	{
		const float Feet = DragPuller->GetActorLocation().Z - DragPuller->GetSimpleCollisionHalfHeight();
		Target = DragPuller->GetActorLocation() - DragPuller->GetActorForwardVector() * DragTrailDistance;
		Target.Z = Feet + 25.0f;
		bPull = true;
	}
	else if (!HasAuthority() && bLimp && FVector::Dist(GetCorpseLocation(), FVector(CorpseAnchor)) > CorpseDriftTolerance)
	{
		// 다른 컴퓨터의 몸이 서버 위치에서 많이 벗어나면 서버 쪽으로 끌어다 둡니다
		Target = CorpseAnchor;
		bPull = true;
	}
	if (!bPull) return;

	if (bLimp && !Bone.IsNone())
	{
		// 잡은 부위만 손 쪽으로 끌고, 나머지 팔다리는 관절에 매달려 흐느적거리며 따라옵니다
		const FVector Gap = Target - GetPartLocation(Bone);
		FVector Velocity = (Gap * DragPullStrength).GetClampedToMaxSize(DragMaxPullSpeed);
		const FVector Current = Body->GetPhysicsLinearVelocity(Bone);
		// 위로 들어 올리지는 않고, 아래로는 중력에 맡깁니다
		Velocity.Z = FMath::Min(Velocity.Z, FMath::Max(Current.Z, 0.0f) + 50.0f);
		if (Gap.Z < 0.0f) Velocity.Z = Current.Z;
		// 턱(리프트 가장자리 등)에 걸려 앞으로 못 나가면 잡은 부위를 살짝 들어 넘깁니다
		const float Wanted = FVector(Velocity.X, Velocity.Y, 0.0f).Size();
		if (Wanted > 60.0f && FVector(Current.X, Current.Y, 0.0f).Size() < Wanted * 0.35f)
			Velocity.Z = FMath::Max(Velocity.Z, DragClimbSpeed);
		Body->SetPhysicsLinearVelocity(Velocity, false, Bone);
		// 무거운 몸은 잡은 부위만 당기면 끊어지듯 남으므로, 나머지 부위도 조금씩 같은 빠르기로 끌려오게 합니다(위아래는 그대로)
		const float Follow = 1.0f - FMath::Exp(-DragBodyFollow * DeltaTime);
		for (FBodyInstance* Part : Body->Bodies)
		{
			if (!Part || Body->GetBoneName(Part->InstanceBoneIndex) == Bone) continue;
			const FVector Now = Part->GetUnrealWorldVelocity();
			FVector Blend = FMath::Lerp(Now, Velocity, Follow);
			Blend.Z = Now.Z;
			Part->SetLinearVelocity(Blend, false);
		}
		Body->WakeAllRigidBodies();
		return;
	}
	if (HasAuthority())
	{
		// 물리 뼈대가 없는 몸은 굳은 채 바닥을 미끄러져 따라옵니다. 위치는 서버가 옮기고 복제합니다
		const FVector Gap = Target - GetActorLocation();
		const FVector Step = FVector(Gap.X, Gap.Y, 0.0f).GetClampedToMaxSize(DragMaxPullSpeed * DeltaTime) * FMath::Min(DragPullStrength * DeltaTime, 1.0f) / FMath::Max(DragPullStrength * DeltaTime, KINDA_SMALL_NUMBER);
		FVector Next = GetActorLocation() + Step;
		FHitResult Floor;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(CorpseFloor), false, this);
		if (GetWorld()->LineTraceSingleByChannel(Floor, Next + FVector(0.0f, 0.0f, 150.0f), Next - FVector(0.0f, 0.0f, 400.0f), ECC_Visibility, Params))
			Next.Z = Floor.ImpactPoint.Z + GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		SetActorLocation(Next);
	}
}

USoundBase* AMonsterBase::GetLookalikeSound(TSubclassOf<AMonsterBase> Class)
{
	const AMonsterBase* Defaults = Class ? Class->GetDefaultObject<AMonsterBase>() : nullptr;
	if (!Defaults) return nullptr;
	return Defaults->AlertSound ? Defaults->AlertSound.Get() : Defaults->MoveSound.Get();
}
