#include "Monster/KidnapperMonster.h"
#include "Items/MonsterDropItem.h"
#include "Dimhallow.h"
#include "Monster/HealthComponent.h"
#include "Monster/LightSourceComponent.h"
#include "DimhallowCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "Animation/AnimSequence.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Monster/MonsterSafeZone.h"
#include "NavigationSystem.h"
#include "AIController.h"
#include "MapGen/EdgeFieldDeathZone.h"
#include "Monster/NavScoutActor.h"
#include "EngineUtils.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"
#include "Monster/SoundSourceSubsystem.h"
#include "Monster/SoundSourceComponent.h"
#include "Components/AudioComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"

AKidnapperMonster::AKidnapperMonster()
{
	// 쉘터의 큰 리프트에서 시체가 팔리는 값. 잡기 어려운 괴물일수록 비쌉니다
	CorpseValue = 350;
	// 자꾸 도망가서 여러 번 맞히기 어려운 괴물이라 체력을 낮춰 둡니다
	MaxHealth = 200.0f;
	// 죽은 자리 옆에 떨어지는 전리품. 판매 리프트에서 팔 수 있습니다
	DropItemClass = AKidnapperHatItem::StaticClass();
	// 아무도 다치게 하지 않고, 맞으면 겁먹고 달아나는 괴물이라 되받아치지 않습니다
	bSwingBackWhenHit = false;
	static ConstructorHelpers::FObjectFinder<USkeletalMesh> BodyMesh(TEXT("/Game/Monster/Kidnapper/SK_Kidnapper.SK_Kidnapper"));

	if (BodyMesh.Succeeded())
	{
		// feet on the bottom of the capsule; the mesh faces +Y, so turn it to face forward
		GetMesh()->SetSkeletalMeshAsset(BodyMesh.Object);
		GetMesh()->SetRelativeLocationAndRotation(FVector(0.0f, 0.0f, -GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight()), FRotator(0.0f, -90.0f, 0.0f));
	}

	static ConstructorHelpers::FObjectFinder<UAnimSequence> IdleAnim(TEXT("/Game/Monster/Kidnapper/Anims/A_Kidnapper_Idle.A_Kidnapper_Idle"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> WalkAnim(TEXT("/Game/Monster/Kidnapper/Anims/A_Kidnapper_Walk.A_Kidnapper_Walk"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> ChaseAnim(TEXT("/Game/Monster/Kidnapper/Anims/A_Kidnapper_Chase.A_Kidnapper_Chase"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> GrabAnim(TEXT("/Game/Monster/Kidnapper/Anims/A_Kidnapper_Grab.A_Kidnapper_Grab"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> CarryAnim(TEXT("/Game/Monster/Kidnapper/Anims/A_Kidnapper_Carry.A_Kidnapper_Carry"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> CarryRunAnim(TEXT("/Game/Monster/Kidnapper/Anims/A_Kidnapper_CarryRun.A_Kidnapper_CarryRun"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> HitAnim(TEXT("/Game/Monster/Kidnapper/Anims/A_Kidnapper_Hit.A_Kidnapper_Hit"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> FleeAnim(TEXT("/Game/Monster/Kidnapper/Anims/A_Kidnapper_Flee.A_Kidnapper_Flee"));
	static ConstructorHelpers::FObjectFinder<USoundBase> Laugh(TEXT("/Game/Monster/Kidnapper/S_Kidnapper_Laugh_01.S_Kidnapper_Laugh_01"));
	static ConstructorHelpers::FObjectFinder<USoundBase> Bells(TEXT("/Game/Monster/Kidnapper/S_Kidnapper_Bells_01.S_Kidnapper_Bells_01"));

	if (IdleAnim.Succeeded()) IdleAnimation = IdleAnim.Object;
	if (WalkAnim.Succeeded()) WalkAnimation = WalkAnim.Object;
	if (ChaseAnim.Succeeded()) MoveAnimation = ChaseAnim.Object;
	if (GrabAnim.Succeeded()) AttackAnimation = GrabAnim.Object;
	if (CarryAnim.Succeeded()) CarryAnimation = CarryAnim.Object;
	if (CarryRunAnim.Succeeded()) CarryRunAnimation = CarryRunAnim.Object;
	if (HitAnim.Succeeded()) HitReactAnimation = HitAnim.Object;
	// 맞으면 낮게 억 하고, 죽을 때는 웃음이 늘어지며 꺼집니다
	static ConstructorHelpers::FObjectFinder<USoundBase> HurtCry(TEXT("/Game/Monster/Kidnapper/S_Kidnapper_Hit.S_Kidnapper_Hit"));
	if (HurtCry.Succeeded()) HitSound = HurtCry.Object;
	static ConstructorHelpers::FObjectFinder<USoundBase> DeathCry(TEXT("/Game/Monster/Kidnapper/S_Kidnapper_Death.S_Kidnapper_Death"));
	if (DeathCry.Succeeded()) DeathSound = DeathCry.Object;
	if (FleeAnim.Succeeded()) FleeRunAnimation = FleeAnim.Object;
	if (Laugh.Succeeded()) LaughSound = Laugh.Object;
	static ConstructorHelpers::FObjectFinder<USoundBase> GrabScare(TEXT("/Game/Monster/Kidnapper/S_Kidnapper_GrabScare.S_Kidnapper_GrabScare"));
	if (GrabScare.Succeeded()) GrabScareSound = GrabScare.Object;
	static ConstructorHelpers::FObjectFinder<USoundBase> CarryTension(TEXT("/Game/Monster/Kidnapper/S_Kidnapper_CarryTension.S_Kidnapper_CarryTension"));
	if (CarryTension.Succeeded()) CarryTensionSound = CarryTension.Object;

	// bells where the other monsters have footsteps: the base class loops this for as long as it is moving,
	// and the clip is a 3 s loop, so the rattle carries on without a seam. Heard further than footsteps,
	// since the bells are what warns a player it is coming. The base class fills FootstepSounds with the
	// common monster steps, which take MoveSound's place when they are there, so clear them: this monster
	// is heard by its bells and nothing else
	FootstepSounds.Reset();
	if (Bells.Succeeded()) MoveSound = Bells.Object;
	MoveSoundRadius = 3000.0f;

	// the flinch runs 0.85 s: the arms fly up over its face, then the guard is held. It stands still for
	// all of it, so the run away starts out of the guard rather than dragging it along the ground
	HitReactDuration = 0.85f;
	HitReactRate = 1.0f;

	// the clips play as made
	bPlayClipsAsMade = true;

	// the walk covers about 146 cm/s at its normal rate. The chase covers 200 cm/s, and its asset already plays it 1.5 times as fast
	WalkAnimationSpeed = 146.0f;
	MoveAnimationSpeed = 300.0f;

	// the chase runs anyone down from far off; carrying a player away (FleeSpeed) stays at the slower 1200
	ChaseSpeed = 2500.0f;
	SightRange = 7500.0f;

	// it arrives at 2500 cm/s, so the grab reaches wider and further than the base swing, or it closes on thin air too often
	AttackStartRange = 300.0f;
	AttackHitRadius = 400.0f;
	AttackHitHalfAngle = 90.0f;

	// the grab is a pounce: its legs and hips are part of the move, so the whole body plays it and stands still while it does
	bFullBodyAttackAnimation = true;

	// the arms clamp shut 0.68 s into the grab
	AttackAnimationHitTime = 0.68f;
	AttackAnimationRate = 1.0f;

	// the clip starts 0.28 s in so the clamp lands as the windup ends, leaving 1.52 s of it to play out before the chase resumes
	AttackResumeDelay = 1.52f;
	AttackCooldown = 2.5f;

	// it carries players off instead of hurting them
	AttackDamage = 0.0f;

	// head and shoulders over a player, so one slung over its shoulder reads as a load
	// rather than a wrestle. This also grows the capsule: see the map module note in README.md
	BodyScale = 1.45f;

}

void AKidnapperMonster::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AKidnapperMonster, CarriedPlayer);
}

void AKidnapperMonster::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// never leave a player locked to a monster that is going away
	if (HasAuthority() && CarriedPlayer)
	{
		StopCarry();
	}
	if (HasAuthority() && bScareRunning)
	{
		EndScareRun();
	}
	if (UAudioComponent* Audio = CarryTensionAudio.Get())
	{
		Audio->Stop();
	}

	Super::EndPlay(EndPlayReason);
}

void AKidnapperMonster::OnRep_CarriedPlayer()
{
	// every machine starts the limp swing from the same moment it sees the load appear
	CarryStartTime = GetWorld()->GetTimeSeconds();

	// the player and this monster arrive in either order, so the player's own handler can run
	// while it still thinks nobody has it. Make sure their capsule stops pushing off our body,
	// which otherwise shoves them off the shoulder and leaves a gap
	if (CarriedPlayer && CarriedPlayer->GetCapsuleComponent())
	{
		CarriedPlayer->GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	}

	// 잡힌 사람 화면(그 사람을 관전하는 화면 포함)에서만 잡히는 순간 점프스케어 소리를 냅니다
	// 메고 가는 동안은 잡힌 사람에게만 쿵쿵거리는 긴장음이 깔리고, 내려지면 서서히 꺼집니다
	const bool bCarryingMe = CarriedPlayer && CarriedPlayer->GetFirstPersonViewer();
	if (bCarryingMe && !CarryTensionAudio.IsValid())
	{
		// 덮칠 때 이미 냈으면 다시 내지 않습니다(덮치는 걸 못 본 경우만 여기서)
		if (GrabScareSound && GetWorld()->GetTimeSeconds() - LastGrabScareTime > 3.0f)
		{
			UGameplayStatics::PlaySound2D(this, GrabScareSound, GrabScareVolume);
			LastGrabScareTime = GetWorld()->GetTimeSeconds();
		}
		if (CarryTensionSound) CarryTensionAudio = UGameplayStatics::SpawnSound2D(this, CarryTensionSound, CarryTensionVolume);
	}
	else if (!bCarryingMe && CarryTensionAudio.IsValid())
	{
		CarryTensionAudio->FadeOut(CarryTensionFadeOut, 0.0f);
		CarryTensionAudio = nullptr;
	}
}

void AKidnapperMonster::PlayAttackAnimation()
{
	Super::PlayAttackAnimation();

	// 덮치기 시작하는 순간, 바로 앞에 있던 사람 화면에서만 점프스케어 소리를 냅니다
	if (!GrabScareSound || GetNetMode() == NM_DedicatedServer) return;
	const APlayerController* Local = GetWorld()->GetFirstPlayerController();
	const ADimhallowCharacter* Me = Local ? Cast<ADimhallowCharacter>(Local->GetViewTarget()) : nullptr; // 관전 중이면 보고 있는 사람 기준
	if (Me && Me->CanPlay() && FVector::Dist(Me->GetActorLocation(), GetActorLocation()) <= GrabScareRange)
	{
		UGameplayStatics::PlaySound2D(this, GrabScareSound, GrabScareVolume);
		LastGrabScareTime = GetWorld()->GetTimeSeconds();
	}
}

PlayerBodyPose::FHangSettings AKidnapperMonster::GetVictimHangSettings() const
{
	// folded over the shoulder rather than speared: a deep fold, the head hanging down
	// the monster's back and only a slow sway, since it is walking rather than thrashing
	PlayerBodyPose::FHangSettings Settings;
	Settings.FoldAngle = 72.0f;
	Settings.HeadDrop = 30.0f;
	Settings.SwingAngle = 9.0f;
	Settings.SwingRate = 1.3f;
	Settings.LegTrail = 0.55f;
	return Settings;
}

float AKidnapperMonster::GetExecuteTime() const
{
	return CarriedPlayer ? GetWorld()->GetTimeSeconds() - CarryStartTime : Super::GetExecuteTime();
}

float AKidnapperMonster::GetHeldProgress() const
{
	if (!CarriedPlayer || CarryDuration <= 0.0f)
	{
		return -1.0f;
	}

	// CarryStartTime is set wherever the load is seen to appear, so this runs down the same on every machine
	const float Gone = (GetWorld()->GetTimeSeconds() - CarryStartTime) / CarryDuration;
	return FMath::Clamp(1.0f - Gone, 0.0f, 1.0f);
}

FVector AKidnapperMonster::GetSpectatePivot() const
{
	// Take it from the mesh, never from an actor location. A character's movement smooths its
	// mesh by shifting it away from the capsule, so the root, the collision capsule, the debug
	// draw and the replicated position all sit where the body is NOT drawn. Aiming the camera at
	// any of those leaves the monster off to one side, by an amount that changes with the frame
	// rate. The mesh component carries that smoothing, so it is where the body actually appears
	// Take it from a bone, not from the component or the actor. Those three all sit in the same
	// place, and the body is drawn well away from them: the skeleton carries the body off its
	// own origin. The carried player is placed from these same bones and does ride on the
	// shoulder you can see, so bones are what follows the drawn body
	const USkeletalMeshComponent* Body = GetMesh();

	if (Body && Body->GetSkeletalMeshAsset())
	{
		const FVector Shoulder = Body->GetBoneLocation(SeatShoulderBone);
		const FVector Neck = Body->GetBoneLocation(SeatNeckBone);

		if (!Shoulder.IsNearlyZero() && !Neck.IsNearlyZero())
		{
			return FMath::Lerp(Shoulder, Neck, 0.5f);
		}
	}

	return GetActorLocation() + FVector(0.0f, 0.0f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight() * 0.4f);
}

UAnimSequence* AKidnapperMonster::GetPostureAnimation(float& OutPlayRate) const
{
	const float Speed = GetVelocity().Size2D();
	UAnimSequence* Clip = nullptr;
	float ClipSpeed = 1.0f;

	if (CarriedPlayer)
	{
		// which carry clip it is on comes from the speed rather than from the server's flee flag, so
		// every machine picks the same one off replicated movement alone
		const bool bRunning = CarryRunAnimation && Speed >= CarryRunMinSpeed;
		Clip = bRunning ? CarryRunAnimation.Get() : CarryAnimation.Get();
		ClipSpeed = bRunning ? CarryRunAnimationSpeed : CarryAnimationSpeed;
	}
	else if (FleeRunAnimation && GetState() == EMonsterState::Flee)
	{
		// running from a light or a shot. The state is replicated, so every machine agrees on it
		Clip = FleeRunAnimation.Get();
		ClipSpeed = FleeRunAnimationSpeed;
	}

	if (!Clip)
	{
		return nullptr;
	}

	// the clip takes over the whole body, paced by how fast it is actually moving so the feet stay with
	// the ground, and capped so a clip never scurries when the speed outruns its stride
	OutPlayRate = Speed >= MoveAnimationMinSpeed ? FMath::Min(Speed / FMath::Max(ClipSpeed, 1.0f), PostureAnimationMaxRate) : 0.0f;
	return Clip;
}

void AKidnapperMonster::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	// 죽은 몸은 쓰러진 채로 아무것도 하지 않습니다
	if (IsDead()) return;

	// the carried player rides on the shoulder. This runs on every machine, not just the server:
	// it is worked out from replicated state, and the owning client would otherwise turn its own
	// pawn back to face wherever its controller points
	if (CarriedPlayer)
	{
		if (HasAuthority() && (!IsValid(CarriedPlayer) || !CarriedPlayer->CanPlay()))
		{
			StopCarry();
		}
		else if (IsValid(CarriedPlayer))
		{
			// ride on the shoulder. Taking the seat from two bones keeps it right whichever way
			// the mesh's own axes point, and it follows the carry walk's heave by itself
			const FVector Shoulder = GetMesh()->GetBoneLocation(SeatShoulderBone);
			const FVector Neck = GetMesh()->GetBoneLocation(SeatNeckBone);
			const FVector Seat = FMath::Lerp(Shoulder, Neck, SeatTowardNeck) + FVector(0.0f, 0.0f, SeatLift);
			// the actor origin sits at the middle of their capsule, which is roughly their belly
			CarriedPlayer->SetActorLocationAndRotation(Seat, FRotator(0.0f, GetActorRotation().Yaw + CarriedYaw, 0.0f),
				false, nullptr, ETeleportType::TeleportPhysics);
		}
	}

	// it laughs the moment it starts after someone. The state is replicated, so reading it here lets every
	// machine play the laugh where the monster stands without an RPC of its own
	if (GetState() != LaughedAtState)
	{
		if (GetState() == EMonsterState::Chase)
		{
			PlayChaseLaugh();
		}

		LaughedAtState = GetState();
	}
}

void AKidnapperMonster::PlayChaseLaugh()
{
	UWorld* World = GetWorld();

	// cosmetic, so the dedicated server stays quiet, and one laugh does not land on top of another
	if (!LaughSound || !World || GetNetMode() == NM_DedicatedServer || World->GetTimeSeconds() < NextChaseSoundTime)
	{
		return;
	}

	NextChaseSoundTime = World->GetTimeSeconds() + ChaseSoundCooldown;

	// out of its head, falling off over the same distance the other monsters' roars do
	USoundAttenuation* Attenuation = NewObject<USoundAttenuation>(GetTransientPackage());
	Attenuation->Attenuation = USoundSourceSubsystem::MakeAttenuation(ChaseSoundRadius);
	// started at ChaseSoundStartTime, so the silence the recording opens with is never heard
	ChaseSoundAudio = UGameplayStatics::SpawnSoundAttached(LaughSound, GetMesh(), HeadBone, FVector::ZeroVector,
		EAttachLocation::SnapToTarget, true, 1.0f, 1.0f, ChaseSoundStartTime, Attenuation);

	// only the opening of the clip is the laugh: it is faded out before the jingle behind it is heard.
	// Both times are measured from the clip's start, so the wait is what is left of the laugh from where it began
	if (ChaseSoundAudio.IsValid())
	{
		const float LaughRemaining = FMath::Max(ChaseSoundLength - ChaseSoundStartTime, 0.01f);
		World->GetTimerManager().SetTimer(ChaseSoundTimer, this, &AKidnapperMonster::FadeOutChaseLaugh, LaughRemaining, false);
	}
}

void AKidnapperMonster::FadeOutChaseLaugh()
{
	if (UAudioComponent* Audio = ChaseSoundAudio.Get())
	{
		if (ChaseSoundFadeOut > 0.0f)
		{
			Audio->FadeOut(ChaseSoundFadeOut, 0.0f);
		}
		else
		{
			Audio->Stop();
		}
	}

	ChaseSoundAudio = nullptr;
}

void AKidnapperMonster::StartScare(const FVector& ThreatLocation, float Duration)
{
	const float Now = GetWorld()->GetTimeSeconds();
	const bool bNewScare = Now >= ScaredUntilTime;

	ScareFrom = ThreatLocation;
	// a light held on it renews the run, but never cuts short the longer one a shot started
	ScaredUntilTime = FMath::Max(ScaredUntilTime, Now + (Duration >= 0.0f ? Duration : ScaredDuration));

	// whoever it was after is forgotten: it starts over once it has calmed down
	ChaseTarget = nullptr;
	SeenPlayers.Empty();

	if (IsAttacking())
	{
		CancelAttack();
	}

	// a light held on it keeps the run going, but the arms only fly up the first time
	if (bNewScare)
	{
		SetState(EMonsterState::Flee);
		StopMove();
		StartHitReact();

		// a fright during the run after a drop cuts that run short, and the new one picks its own way off
		DropRunEndTime = 0.0f;
		if (bScareRunning)
		{
			EndScareRun();
		}
	}
}

bool AKidnapperMonster::RunAlongFlee()
{
	// 몸이 길찾기 기준보다 넓어서 나무와 바위 사이 같은 틈에 끼면 제자리에서 계속 밀기만 합니다.
	// 달리는 중인데 FleeStuckTime 동안 거의 못 움직이면 그 방향을 버리고 다른 방향으로 다시 고릅니다
	// 길을 따라가는 중인지와 상관없이, FleeStuckTime 동안 실제로 움직인 거리로 판정합니다
	const float Now = GetWorld()->GetTimeSeconds();
	// 끼인 곳에서 빠져나오는 중에는 그 이동을 끝까지 둡니다
	if (Now < FleeEscapeUntil) return true;
	if (FleeStuckSince < 0.0f || Now - FleeStuckSince >= FleeStuckTime)
	{
		const bool bStuck = FleeStuckSince >= 0.0f && FVector::Dist2D(GetActorLocation(), FleeStuckFrom) < FleeStuckSpeed * FleeStuckTime;
		// 잘 움직이던 동안의 자리는, 끼었을 때 되돌아갈 곳으로 기억해 둡니다(지금 자리 말고 그 전 확인 자리: 끼기 직전일 수 있어서)
		if (!bStuck && FleeStuckSince >= 0.0f) FleeLastGoodLocation = FleeStuckFrom;
		FleeStuckSince = Now;
		FleeStuckFrom = GetActorLocation();
		if (bStuck)
		{
			// 끼인 쪽(지금 몸이 가려던 쪽)을 빼고 다시 고릅니다
			const FVector Heading = (FleeGoal - GetActorLocation()).GetSafeNormal2D();
			FleeAvoidDirection = Heading.IsNearlyZero() ? FleeDirection : Heading;
			StopMove();
			PickFleeDirection();
			if (AdvanceFleeGoal() && MoveToward(FleeGoal, FleeSpeed, 100.0f))
			{
				SetDebugTarget(FleeGoal);
				return true;
			}
			// 끼인 자리가 길(내비게이션) 밖으로 밀려나 있으면 어느 쪽도 길이 없다고 나옵니다.
			// 길이 없으면 몸이 바위 같은 충돌 안에 끼어 어느 쪽으로도 못 움직이는 상태입니다.
			// 마지막으로 잘 움직이던 자리로 옮겨 놓고(몇 m 뒤), 끼인 방향을 빼고 다시 고릅니다
			if (!FleeLastGoodLocation.IsNearlyZero())
			{
				StopMove();
				SetActorLocation(FleeLastGoodLocation, false, nullptr, ETeleportType::TeleportPhysics);
				FleeStuckFrom = FleeLastGoodLocation;
				PickFleeDirection();
				if (AdvanceFleeGoal()) MoveToward(FleeGoal, FleeSpeed, 100.0f);
				FleeEscapeUntil = Now + FleeStuckTime;
				return true;
			}
		}
	}

	// 목표에 닿기 전에(남은 시간이 FleeChainLeadTime 안쪽) 같은 방향으로 다음 목표를 미리 이어 줘서, 감속해 멈췄다 다시 가속하지 않게 합니다
	// 기준은 거리 대신 "남은 시간"입니다. 이 판단은 PerceptionInterval이나 한 프레임 중 긴 쪽마다 한 번이라, 그 사이 갈 거리만큼 더 일찍 넘깁니다.
	// 그래서 프레임이 낮은 컴퓨터에서도 목표를 지나치기 전에 이어 줍니다
	const float ChainSpeed = FMath::Max(GetVelocity().Size2D(), 100.0f);
	const float DecisionStep = FMath::Max(PerceptionInterval, GetWorld()->GetDeltaSeconds());
	const float ChainDistance = ChainSpeed * (FleeChainLeadTime + DecisionStep);
	if (bChainFleeGoals && IsMoving() && FVector::Dist2D(GetActorLocation(), FleeGoal) < ChainDistance)
	{
		const FVector OldGoal = FleeGoal;
		if (AdvanceFleeGoal() && FVector::Dist2D(OldGoal, FleeGoal) > 200.0f)
		{
			MoveToward(FleeGoal, FleeSpeed, 100.0f);
		}
		else
		{
			FleeGoal = OldGoal;
		}
	}

	bool bRunning = MoveToward(FleeGoal, FleeSpeed, 100.0f) && IsMoving();

	// reached the end of what the navigation gave it: push the goal on along the same line
	if (!bRunning && AdvanceFleeGoal())
	{
		bRunning = MoveToward(FleeGoal, FleeSpeed, 100.0f);
	}

	// that line is out of room: turn into whatever still leads away from the grab and carry on
	if (!bRunning)
	{
		PickFleeDirection();
		bRunning = AdvanceFleeGoal() && MoveToward(FleeGoal, FleeSpeed, 100.0f);
	}

	if (bRunning)
	{
		SetDebugTarget(FleeGoal);
	}
	else
	{
		ClearDebugTarget();
	}

	return bRunning;
}

void AKidnapperMonster::BeginScareRun()
{
	// 겁먹고 도망칠 때도 메고 달릴 때와 같은 방식으로 뜁니다: 빠른 가속, 구간을 멈추지 않고 이어 달리기, 앞쪽 길 미리 만들기.
	// 15m씩 멈췄다 다시 가속하던 예전 방식은 7초 동안 20m도 못 갔습니다
	bScareRunning = true;
	if (bCarryNavScout && !NavScout)
	{
		FActorSpawnParameters Spawn;
		Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		NavScout = GetWorld()->SpawnActor<ANavScoutActor>(ANavScoutActor::StaticClass(), GetActorLocation(), FRotator::ZeroRotator, Spawn);
	}
	if (SavedMaxAcceleration <= 0.0f)
	{
		SavedMaxAcceleration = GetCharacterMovement()->MaxAcceleration;
		if (CarryMaxAcceleration > 0.0f) GetCharacterMovement()->MaxAcceleration = CarryMaxAcceleration;
	}
	FleeStuckSince = -1.0f;
	FleeEscapeUntil = 0.0f;
	FleeLastGoodLocation = GetActorLocation();
	FleeAvoidDirection = FVector::ZeroVector;

	// the direction is picked away from where the fright came from, which takes the grab spot's place
	GrabLocation = ScareFrom;
	// 큰 방향은 메고 달릴 때처럼 앞에 길이 멀리 뚫린 쪽으로 고르되, 쏜 사람 반대쪽을 크게 칩니다. 정반대만 고집하면 막힌 쪽으로 가다 되돌아옵니다
	CarryBearing = PickCarryBearing();
	PickFleeDirection();
	AdvanceFleeGoal();
}

void AKidnapperMonster::EndScareRun()
{
	bScareRunning = false;
	if (CarriedPlayer) return;
	if (SavedMaxAcceleration > 0.0f)
	{
		GetCharacterMovement()->MaxAcceleration = SavedMaxAcceleration;
		SavedMaxAcceleration = 0.0f;
	}
	if (NavScout)
	{
		NavScout->Destroy();
		NavScout = nullptr;
	}
}

void AKidnapperMonster::OnHit(float Damage, AController* EventInstigator, AActor* DamageCauser)
{
	// away from whoever fired, or failing that from whatever hit it
	const APawn* Shooter = EventInstigator ? EventInstigator->GetPawn() : nullptr;
	const AActor* Source = Shooter ? static_cast<const AActor*>(Shooter) : DamageCauser;
	const FVector Threat = Source ? Source->GetActorLocation() : GetActorLocation() - GetActorForwardVector() * 100.0f;

	if (!bFearsShots)
	{
		return;
	}

	// a shot while it has someone on its shoulder costs it the load
	if (CarriedPlayer)
	{
		DropVictimAndFlee(Threat);
	}

	StartScare(Threat, ShotScaredDuration);
	// once the run is over it keeps to itself for a while longer instead of coming straight back
	CalmUntilTime = FMath::Max(CalmUntilTime, GetWorld()->GetTimeSeconds() + ShotScaredDuration + ShotCalmTime);
}

bool AKidnapperMonster::FindLightThreat(FVector& OutThreat) const
{
	TArray<ULightSourceComponent*> Lights;
	GetLightsShiningOnMe(Lights);

	if (Lights.Num() == 0)
	{
		return false;
	}

	// the middle of them all, so two torches from either side do not cancel each other out into a
	// direction it would run straight back along
	FVector Threat = FVector::ZeroVector;

	for (const ULightSourceComponent* Light : Lights)
	{
		Threat += Light->GetSourceLocation();
	}

	OutThreat = Threat / Lights.Num();
	return true;
}

bool AKidnapperMonster::FindMusicBoxThreat(FVector& OutThreat) const
{
	const USoundSourceSubsystem* Sounds = GetWorld() ? GetWorld()->GetSubsystem<USoundSourceSubsystem>() : nullptr;

	if (!Sounds)
	{
		return false;
	}

	// the music box calms the other monsters; this one runs from it. The nearest one playing is what it
	// puts behind itself
	float Nearest = TNumericLimits<float>::Max();

	for (const TWeakObjectPtr<USoundSourceComponent>& WeakSource : Sounds->GetSoundSources())
	{
		const USoundSourceComponent* Source = WeakSource.Get();

		// a sound from inside a safe zone such as the shelter does not get out
		if (!Source || !Source->bCalmsMonsters || !Source->IsPlaying() || !Source->IsPointInRange(GetActorLocation())
			|| AMonsterSafeZone::IsPointSafe(this, Source->GetSourceLocation()))
		{
			continue;
		}

		const float Distance = FVector::DistSquared(Source->GetSourceLocation(), GetActorLocation());

		if (Distance < Nearest)
		{
			Nearest = Distance;
			OutThreat = Source->GetSourceLocation();
		}
	}

	return Nearest < TNumericLimits<float>::Max();
}

bool AKidnapperMonster::FindStareThreat(FVector& OutThreat)
{
	const UWorld* World = GetWorld();

	if (!World)
	{
		return false;
	}

	const float Limit = FMath::Cos(FMath::DegreesToRadians(StareAngle));
	bool bStared = false;

	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		const APlayerController* PC = It->Get();
		ADimhallowCharacter* Player = PC ? Cast<ADimhallowCharacter>(PC->GetPawn()) : nullptr;

		// anyone in a monster's hands has their view taken off them, the player over its own shoulder most
		// of all: a camera the game points at it is not a stare
		if (!Player || !Player->CanPlay() || Player->IsBeingExecuted() || Player == CarriedPlayer)
		{
			continue;
		}

		FVector Eyes;
		FRotator Look;
		Player->GetActorEyesViewPoint(Eyes, Look);

		const FVector ToMe = GetActorLocation() - Eyes;
		const float Distance = ToMe.Size();

		if (Distance > StareRange || Distance <= KINDA_SMALL_NUMBER)
		{
			continue;
		}

		// how near the middle of their view it sits, and whether anything stands between the two of them
		if (FVector::DotProduct(ToMe / Distance, Look.Vector()) < Limit
			|| !CanSeePoint(Player->GetActorLocation(), Player, true, StareRange))
		{
			continue;
		}

		OutThreat = Eyes;
		bStared = true;
		break;
	}

	if (!bStared)
	{
		StaredAtSince = 0.0f;
		return false;
	}

	// it takes a held look, not a glance. Once it has bolted, a look that keeps hold of it keeps it going
	if (StaredAtSince <= 0.0f)
	{
		StaredAtSince = World->GetTimeSeconds();
	}

	return World->GetTimeSeconds() - StaredAtSince >= StareTime;
}

bool AKidnapperMonster::FindFearThreat(FVector& OutThreat)
{
	// in the order they reach it: the light on its face, the music it cannot stand, then the eyes on it
	if (bFearsLight && FindLightThreat(OutThreat))
	{
		return true;
	}

	if (bFearsMusicBox && FindMusicBoxThreat(OutThreat))
	{
		return true;
	}

	// the stare is measured even while switched off, so its clock does not jump when it is turned back on
	const bool bStared = FindStareThreat(OutThreat);

	return bFearsStare && bStared;
}

void AKidnapperMonster::DropVictimAndFlee(const FVector& ThreatLocation)
{
	// setting them down starts the calm after a drop, so it leaves them alone while they get up and away.
	// The fright takes over from the run the drop would have carried on with: this one has a direction of
	// its own, away from whatever it was, and the arms go up first
	StopCarry();
	DropRunEndTime = 0.0f;
	StartScare(ThreatLocation);
}

bool AKidnapperMonster::CanTouchAttack() const
{
	// it sets a player down right in front of itself, well inside its own reach, so walking into them
	// has to count for nothing until the calm after a drop is over. Its eyes are closed to them too:
	// see the calm in UpdateState
	const UWorld* World = GetWorld();

	return CarriedPlayer == nullptr && World && World->GetTimeSeconds() >= CalmUntilTime && World->GetTimeSeconds() >= ScaredUntilTime;
}

bool AKidnapperMonster::TakeAttackVictim(ADimhallowCharacter* Player)
{
	// the Kidnapper never hurts anyone: it takes the first player it catches and leaves the rest alone
	if (HasAuthority() && !CarriedPlayer && IsValid(Player) && Player->CanPlay() && !Player->IsBeingExecuted())
	{
		StartCarry(Player);
	}

	return true;
}

void AKidnapperMonster::StartCarry(ADimhallowCharacter* Player)
{
	CarriedPlayer = Player;
	CarryEndTime = GetWorld()->GetTimeSeconds() + CarryDuration;

	// 앞쪽 길을 미리 만들어 둘 정찰점을 띄웁니다. 메고 있는 동안만 있습니다
	if (bCarryNavScout && !NavScout)
	{
		FActorSpawnParameters Spawn;
		Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		NavScout = GetWorld()->SpawnActor<ANavScoutActor>(ANavScoutActor::StaticClass(), GetActorLocation(), FRotator::ZeroRotator, Spawn);
	}
	FleeStuckSince = -1.0f;
	FleeLastGoodLocation = GetActorLocation();

	// off at a run, one direction at a time, for as long as it has them. The first direction is picked
	// while the others are still on record, so the run leads away from them
	GrabLocation = GetActorLocation();
	CarryBearing = FVector::ZeroVector;
	PickFleeDirection();
	CarryBearing = FleeDirection.GetSafeNormal2D();
	// 큰 방향은 맵 안쪽으로 멀리 뻗을 수 있는 쪽으로 정하고, 첫 방향도 그쪽에 맞춰 다시 고릅니다
	if (bPickBearingByPlayArea)
	{
		CarryBearing = PickCarryBearing();
		PickFleeDirection();
	}
	AdvanceFleeGoal();

	// 메고 있는 동안은 출발·재출발이 빠르게 가속력을 올립니다
	SavedMaxAcceleration = GetCharacterMovement()->MaxAcceleration;
	if (CarryMaxAcceleration > 0.0f) GetCharacterMovement()->MaxAcceleration = CarryMaxAcceleration;

	ChaseTarget = nullptr;
	SeenPlayers.Empty();

	// locks their input and tells every machine they are held
	Player->BeginExecutionOnServer(this);

	OnRep_CarriedPlayer();
	ForceNetUpdate();
}

void AKidnapperMonster::StopCarry()
{
	if (SavedMaxAcceleration > 0.0f)
	{
		GetCharacterMovement()->MaxAcceleration = SavedMaxAcceleration;
		SavedMaxAcceleration = 0.0f;
	}
	if (NavScout)
	{
		NavScout->Destroy();
		NavScout = nullptr;
	}
	ADimhallowCharacter* Player = CarriedPlayer;
	CarriedPlayer = nullptr;
	OnRep_CarriedPlayer();

	// set them down behind, on the ground rather than inside us. Behind, because it runs straight on from
	// here: a player set down in front is something it then has to path around, or shoves along with it.
	// The two capsules are kept clear of each other, so the drop never starts inside the monster
	const float Clearance = GetCapsuleComponent()->GetScaledCapsuleRadius() + 10.0f
		+ (IsValid(Player) ? Player->GetCapsuleComponent()->GetScaledCapsuleRadius() : 0.0f);
	FVector Drop = GetActorLocation() - GetActorForwardVector().GetSafeNormal2D() * (DropDistance + Clearance);

	if (!ProjectToNav(Drop))
	{
		Drop = GetActorLocation();
	}

	if (IsValid(Player))
	{
		Player->EndExecutionOnServer();
		Player->SetActorLocation(Drop + FVector(0.0f, 0.0f, Player->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 5.0f),
			false, nullptr, ETeleportType::TeleportPhysics);
	}

	// leave them alone for a while instead of snatching them straight back up
	CalmUntilTime = GetWorld()->GetTimeSeconds() + DropCalmTime;
	ChaseTarget = nullptr;
	SeenPlayers.Empty();
	StopMove();

	// and do not stand about where they were set down: it holds the way it was already running for a
	// moment longer, so it disappears off instead of circling the spot it just left
	DropRunEndTime = GetWorld()->GetTimeSeconds() + DropRunTime;
	// the run picks its way away from where they were set down, which is behind it
	ScareFrom = Drop;
	ForceNetUpdate();
}

void AKidnapperMonster::PickFleeDirection()
{
	// the room to run is read off the navigation, so measure from a point that is on it
	FVector Origin = GetActorLocation();
	ProjectToNav(Origin);

	// the way it would rather go: away from the rest of the group, who are on record at the grab, and
	// away from the grab spot itself, which only counts once it has already been running
	FVector Preferred = FVector::ZeroVector;
	const APawn* Victim = CarriedPlayer;

	for (const TPair<TWeakObjectPtr<APawn>, FSeenPlayer>& Seen : SeenPlayers)
	{
		const APawn* Player = Seen.Key.Get();

		if (Player && Player != Victim)
		{
			Preferred += (Origin - Player->GetActorLocation()).GetSafeNormal2D();
		}
	}

	Preferred = (Preferred + (Origin - GrabLocation).GetSafeNormal2D()).GetSafeNormal2D();

	// 메고 가는 동안은 잡을 때 정한 큰 방향을 기준으로 삼고, 거기서 벗어난 방향은 강하게 깎습니다(돌아가더라도 다시 그 방향으로)
	// 겁먹고 도망칠 때도 같은 식으로, 겁먹은 곳 반대쪽 큰 방향을 지킵니다(길 끝에서 쏜 사람 쪽으로 되돌아오지 않게)
	const bool bUseBearing = (CarriedPlayer || bScareRunning) && bKeepCarryBearing && !CarryBearing.IsNearlyZero();
	if (bUseBearing) Preferred = CarryBearing;

	// walk the circle from where it is facing and keep the way with the most room to run, counting a way
	// that also leads away from the others as the better one
	const int32 Tries = FMath::Max(FleeDirectionTries, 1);
	const float StartYaw = GetActorRotation().Yaw;

	FleeDirection = GetActorForwardVector().GetSafeNormal2D();
	float BestScore = -1.0f;

	for (int32 Try = 0; Try < Tries; ++Try)
	{
		const FVector Direction = FRotator(0.0f, StartYaw + 360.0f * Try / Tries, 0.0f).Vector();

		// 방금 끼었던 방향(앞뒤 약 45° 안)은 이번에는 고르지 않습니다
		if (!FleeAvoidDirection.IsNearlyZero() && FVector::DotProduct(Direction, FleeAvoidDirection) > 0.7f) continue;

		// how far the navigation lets it run that way before the floor runs out
		FVector Blocked;
		const float Room = KeepRunInPlayArea(Origin, Direction, UNavigationSystemV1::NavigationRaycast(this, Origin, Origin + Direction * FleeDistance, Blocked)
			? FVector::Dist2D(Origin, Blocked) : FleeDistance);

		// room to run is what matters; pointing the way it would rather go only tips the balance
		const float Openness = FleeDistance > 0.0f ? Room / FleeDistance : 0.0f;
		float Away = Preferred.IsNearlyZero() ? 1.0f : (FVector::DotProduct(Direction, Preferred) + 1.0f) * 0.5f;
		if (bUseBearing) Away = FMath::Pow(Away, CarryBearingSharpness);
		const float Score = Openness * (1.0f - FleeAwayFromPlayersWeight + FleeAwayFromPlayersWeight * Away);

		if (Score > BestScore)
		{
			BestScore = Score;
			FleeDirection = Direction;
		}
	}
	FleeAvoidDirection = FVector::ZeroVector;
}

bool AKidnapperMonster::AdvanceFleeGoal()
{
	// a goal the navigation cannot reach is turned down outright, and on a map smaller than FleeDistance
	// that would end the run before it began. So the goal is only ever the furthest spot along the line
	// that the navigation really does reach, and it is pushed on again each time it is reached.
	// There is no budget on the whole run: it goes on for as long as the caller keeps asking, which is
	// until it sets its load down
	FVector Origin = GetActorLocation();
	ProjectToNav(Origin);

	// stay clear of the edge the ray found, and don't bother running a step shorter than this
	const float EdgeMargin = 80.0f;
	const float MinStep = 200.0f;

	if (FleeDirection.IsNearlyZero())
	{
		return false;
	}

	FVector Blocked;
	const float Room = KeepRunInPlayArea(Origin, FleeDirection, UNavigationSystemV1::NavigationRaycast(this, Origin, Origin + FleeDirection * FleeDistance, Blocked)
		? FVector::Dist2D(Origin, Blocked) - EdgeMargin : FleeDistance);

	if (Room < MinStep)
	{
		return false;
	}

	FleeGoal = Origin + FleeDirection * Room;
	ProjectToNav(FleeGoal);
	return true;
}

float AKidnapperMonster::KeepRunInPlayArea(const FVector& Origin, const FVector& Direction, float Room) const
{
	// 사람을 멘 채로는 외곽 갈대밭으로 나가지 않습니다. 나가면 메인 사람이 외곽에 오래 머문 것으로 쳐져 하늘 손에 죽습니다
	if (!CarriedPlayer || Room <= 0.0f) return Room;
	if (!bLookedForEdgeField)
	{
		bLookedForEdgeField = true;
		for (TActorIterator<AEdgeFieldDeathZone> It(GetWorld()); It; ++It)
		{
			EdgeField = *It;
			break;
		}
	}
	const AEdgeFieldDeathZone* Field = EdgeField.Get();
	// 이미 밖에 있으면(밖에서 잡았으면) 막지 않습니다. 막으면 갈 곳이 없어 멈춰 버립니다
	if (!Field || !Field->IsInsidePlayArea(Origin)) return Room;
	// 그 방향으로 조금씩 나아가며 영역 밖으로 나가는 지점을 찾고, 그보다 CarryPlayAreaMargin 앞에서 멈춥니다
	constexpr float Step = 200.0f;
	for (float Along = Step; Along <= Room + Step; Along += Step)
	{
		const float Probe = FMath::Min(Along, Room) + CarryPlayAreaMargin;
		if (!Field->IsInsidePlayArea(Origin + Direction * Probe))
			return FMath::Max(0.0f, FMath::Min(Along, Room) - Step);
	}
	return Room;
}

FVector AKidnapperMonster::PickCarryBearing() const
{
	// 각 방향으로 플레이 영역 끝까지 얼마나 남았는지 재고(최대 CarryBearingReach), 다른 플레이어들에게서 멀어지는 쪽과
	// 바로 앞에 달릴 길이 있는 쪽을 함께 따져 큰 방향을 고릅니다. 맵 끝 가까운 쪽을 골라 금방 꺾이는 일을 줄입니다
	FVector Origin = GetActorLocation();
	ProjectToNav(Origin);
	FVector AwayFromOthers = FVector::ZeroVector;
	for (const TPair<TWeakObjectPtr<APawn>, FSeenPlayer>& Seen : SeenPlayers)
	{
		const APawn* Player = Seen.Key.Get();
		if (Player && Player != CarriedPlayer) AwayFromOthers += (Origin - Player->GetActorLocation()).GetSafeNormal2D();
	}
	// 겁먹고 도망칠 때는 겁먹은 곳(쏜 사람)에서 멀어지는 쪽을 훨씬 크게 칩니다
	if (bScareRunning) AwayFromOthers += (Origin - ScareFrom).GetSafeNormal2D() * 3.0f;
	AwayFromOthers = AwayFromOthers.GetSafeNormal2D();

	const AEdgeFieldDeathZone* Field = EdgeField.Get();
	const int32 Tries = FMath::Max(FleeDirectionTries, 1);
	FVector Best = FleeDirection.GetSafeNormal2D();
	float BestScore = -1.0f;
	for (int32 Try = 0; Try < Tries; ++Try)
	{
		const FVector Direction = FRotator(0.0f, 360.0f * Try / Tries, 0.0f).Vector();
		// 플레이 영역 끝까지 남은 거리(10m 단위로 확인)
		float Reach = CarryBearingReach;
		if (Field && Field->IsInsidePlayArea(Origin))
		{
			for (float Along = 1000.0f; Along <= CarryBearingReach; Along += 1000.0f)
			{
				if (!Field->IsInsidePlayArea(Origin + Direction * (Along + CarryPlayAreaMargin)))
				{
					Reach = Along - 1000.0f;
					break;
				}
			}
		}
		// 바로 앞에 길이 있는지(없으면 출발부터 꺾여야 함)
		FVector Blocked;
		const float Near = UNavigationSystemV1::NavigationRaycast(const_cast<AKidnapperMonster*>(this), Origin, Origin + Direction * 2000.0f, Blocked) ? FVector::Dist2D(Origin, Blocked) : 2000.0f;
		const float Away = AwayFromOthers.IsNearlyZero() ? 1.0f : (FVector::DotProduct(Direction, AwayFromOthers) + 1.0f) * 0.5f;
		const float AwayFactor = bScareRunning ? 0.1f + 0.9f * Away * Away : 0.5f + 0.5f * Away;
		const float Score = (Reach / CarryBearingReach) * (0.4f + 0.6f * Near / 2000.0f) * AwayFactor;
		if (Score > BestScore)
		{
			BestScore = Score;
			Best = Direction;
		}
	}
	return Best;
}

void AKidnapperMonster::UpdateNavScout()
{
	// 달리는 방향으로 최고 속도로 CarryNavScoutLeadTime 걸리는 거리 앞에 둡니다. 납치범이 거기 닿기 전에 길이 다 만들어져 있도록
	if (!NavScout) return;
	FVector Ahead = FleeDirection.GetSafeNormal2D();
	if (Ahead.IsNearlyZero()) Ahead = GetVelocity().GetSafeNormal2D();
	if (Ahead.IsNearlyZero()) Ahead = GetActorForwardVector().GetSafeNormal2D();
	// 앞서는 거리는 시간으로 정합니다(최고 속도로 CarryNavScoutLeadTime 뒤에 닿을 곳). 길을 만드는 시간이 오래 걸리는 느린 컴퓨터에서도 미리 깔려 있게
	NavScout->SetActorLocation(GetActorLocation() + Ahead * FleeSpeed * CarryNavScoutLeadTime);
}

void AKidnapperMonster::UpdateState()
{
	const float Now = GetWorld()->GetTimeSeconds();

	// carrying someone off: it runs with them, and keeps running until it sets them down
	if (CarriedPlayer)
	{
		// anything it is afraid of costs it the load: the player goes down where it stands and it runs
		// on with nothing. A shot does the same, from OnHit
		FVector Threat;

		if (FindFearThreat(Threat))
		{
			DropVictimAndFlee(Threat);
			return;
		}

		if (Now >= CarryEndTime)
		{
			StopCarry();
			return;
		}

		// the state change stops the move it was on, so the run is asked for after it
		SetState(EMonsterState::Flee);
		RunAlongFlee();
		UpdateNavScout();
		return;
	}

	UpdateSeenPlayers();

	// whatever frightens it keeps frightening it for as long as it is there
	FVector Threat;

	if (FindFearThreat(Threat))
	{
		StartScare(Threat);
	}

	// frightened: the arms go up on the spot, and the run starts as the flinch ends
	if (Now < ScaredUntilTime)
	{
		if (IsHitReacting())
		{
			ClearDebugTarget();
			StopMove();
			return;
		}

		SetState(EMonsterState::Flee);

		// the state change stops the move it was on, so the run is asked for after it
		if (!bScareRunning)
		{
			BeginScareRun();
		}
		RunAlongFlee();
		UpdateNavScout();
		return;
	}

	// just set someone down: it keeps running the way it was carrying them, the same way it runs with
	// them on its shoulder, so it leaves the spot far behind rather than turning back round it
	if (Now < DropRunEndTime)
	{
		SetState(EMonsterState::Flee);
		if (!bScareRunning)
		{
			BeginScareRun();
		}
		RunAlongFlee();
		UpdateNavScout();
		return;
	}

	if (bScareRunning)
	{
		EndScareRun();
	}

	if (IsAttacking())
	{
		return;
	}

	// the run is over: leave everyone alone for the rest of the calm and walk off
	if (Now < CalmUntilTime)
	{
		SeenPlayers.Empty();
		ChaseTarget = nullptr;
		ClearDebugTarget();
		SetState(EMonsterState::Wander);
		TickWander();
		return;
	}

	// keep our target until we've lost them for LoseSightTime, which is when they drop out of the record.
	// other players coming into sight or getting closer don't change it
	if (!SeenPlayers.Contains(ChaseTarget))
	{
		ChaseTarget = nullptr;

		// pick whoever came into sight first out of the players we can see right now
		float EarliestTime = TNumericLimits<float>::Max();

		for (const TPair<TWeakObjectPtr<APawn>, FSeenPlayer>& Seen : SeenPlayers)
		{
			if (Seen.Value.LastSeenTime == Now && Seen.Value.FirstSeenTime < EarliestTime)
			{
				EarliestTime = Seen.Value.FirstSeenTime;
				ChaseTarget = Seen.Key;
			}
		}
	}

	if (const APawn* Target = ChaseTarget.Get())
	{
		SetDebugTarget(Target->GetActorLocation());

		// no roar: the chase starts the moment we see them
		if (FVector::Dist(GetActorLocation(), Target->GetActorLocation()) <= AttackStartRange)
		{
			StartAttack(Target->GetActorLocation());
		}
		else
		{
			SetState(EMonsterState::Chase);
			MoveToward(Target->GetActorLocation(), ChaseSpeed, AttackStartRange * 0.5f);
		}

		return;
	}

	// nobody to chase
	ClearDebugTarget();

	SetState(EMonsterState::Wander);
	TickWander();
}

void AKidnapperMonster::UpdateSeenPlayers()
{
	const float Now = GetWorld()->GetTimeSeconds();

	TArray<APawn*> VisiblePlayers;
	GetVisiblePlayers(VisiblePlayers);

	for (APawn* Player : VisiblePlayers)
	{
		FSeenPlayer* Seen = SeenPlayers.Find(Player);

		// new to the record?
		if (!Seen)
		{
			Seen = &SeenPlayers.Add(Player);
			Seen->FirstSeenTime = Now;
		}

		Seen->LastSeenTime = Now;
	}

	// forget players who are gone, dead, or out of sight for too long. They start over if we see them again
	for (auto It = SeenPlayers.CreateIterator(); It; ++It)
	{
		const APawn* Player = It.Key().Get();
		const UHealthComponent* Health = Player ? Player->FindComponentByClass<UHealthComponent>() : nullptr;

		const auto* Character = Cast<ADimhallowCharacter>(Player);
		if (!Player || (Character && !Character->CanPlay()) || (Health && Health->IsDead()) || Now - It.Value().LastSeenTime > LoseSightTime)
		{
			It.RemoveCurrent();
		}
	}
}
