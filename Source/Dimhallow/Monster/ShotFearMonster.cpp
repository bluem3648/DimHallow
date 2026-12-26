#include "Monster/ShotFearMonster.h"
#include "Items/MonsterDropItem.h"
#include "Monster/HealthComponent.h"
#include "DimhallowCharacter.h"
#include "Engine/World.h"
#include "GameFramework/Controller.h"
#include "GameFramework/Pawn.h"
#include "Animation/AnimSequence.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Components/MaterialBillboardComponent.h"
#include "Net/UnrealNetwork.h"
#include "GameFramework/GameStateBase.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundAttenuation.h"
#include "Monster/SoundSourceSubsystem.h"
#include "Dimhallow.h"
#include "EngineUtils.h"

AShotFearMonster::AShotFearMonster()
{
	// 쉘터의 큰 리프트에서 시체가 팔리는 값. 잡기 어려운 괴물일수록 비쌉니다
	CorpseValue = 450;
	// 자꾸 도망가서 여러 번 맞히기 어려운 괴물이라 체력을 낮춰 둡니다
	MaxHealth = 200.0f;
	// 죽은 자리 옆에 떨어지는 전리품. 판매 리프트에서 팔 수 있습니다
	DropItemClass = AShotFearAntlerItem::StaticClass();
	// a long, four legged body, but the capsule stays as narrow as the nav mesh expects, or paths hug walls it can't fit past.
	// The touch margin below reaches out to the head and the rump instead
	SetBaseCapsuleSize(35.0f, 100.0f);

	// its own hooves, one per foot coming down, a cry when it spots a player and when it is shot, and its kill
	FootstepSounds.Reset();
	for (int32 Index = 1; Index <= 15; ++Index)
	{
		const FString Path = FString::Printf(TEXT("/Game/Audio/Monster/ShotFear/SF_Step_%02d.SF_Step_%02d"), Index, Index);
		ConstructorHelpers::FObjectFinder<USoundBase> Step(*Path);
		if (Step.Succeeded()) FootstepSounds.Add(Step.Object);
	}
	FootstepBones = { TEXT("STAG_-L-Foot"), TEXT("STAG_-R-Foot"), TEXT("STAG_-L-Hand"), TEXT("STAG_-R-Hand") };
	FootstepMinGap = 0.1f;
	// the hooves carry louder than the other monsters' steps
	MoveSoundVolume = 0.6f;
	static ConstructorHelpers::FObjectFinder<USoundBase> Spot(TEXT("/Game/Audio/Monster/ShotFear/SF_Alert.SF_Alert"));
	static ConstructorHelpers::FObjectFinder<USoundBase> Cry(TEXT("/Game/Audio/Monster/ShotFear/SF_HitCry.SF_HitCry"));
	static ConstructorHelpers::FObjectFinder<USoundBase> Kill(TEXT("/Game/Audio/Monster/ShotFear/SF_Execute.SF_Execute"));
	if (Spot.Succeeded()) ChaseSound = Spot.Object;
	if (Cry.Succeeded()) RearSound = Cry.Object;
	// 맞을 때는 일어서며 우는 소리(RearSound)가 나고, 죽을 때는 길게 웁니다
	static ConstructorHelpers::FObjectFinder<USoundBase> DeathCry(TEXT("/Game/Audio/Monster/ShotFear/SF_Death.SF_Death"));
	if (DeathCry.Succeeded()) DeathSound = DeathCry.Object;
	if (Kill.Succeeded()) ExecuteSound = Kill.Object;
	// the shriek of the light monsters' kills as it catches someone
	static ConstructorHelpers::FObjectFinder<USoundBase> ScreamA(TEXT("/Game/Audio/Monster/LightSeeker/LS_Execute.LS_Execute"));
	static ConstructorHelpers::FObjectFinder<USoundBase> ScreamB(TEXT("/Game/Audio/Monster/LightFear/LF_Execute.LF_Execute"));
	if (ScreamA.Succeeded()) ExecuteScreamSounds.Add(ScreamA.Object);
	if (ScreamB.Succeeded()) ExecuteScreamSounds.Add(ScreamB.Object);

	static ConstructorHelpers::FObjectFinder<USkeletalMesh> BodyMesh(TEXT("/Game/Monster/ShotFear/SK_ShotFear.SK_ShotFear"));

	if (BodyMesh.Succeeded())
	{
		// feet on the bottom of the capsule; the mesh faces +Y, so turn it to face forward
		GetMesh()->SetSkeletalMeshAsset(BodyMesh.Object);
		GetMesh()->SetRelativeLocationAndRotation(FVector(0.0f, 0.0f, -GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight()), FRotator(0.0f, -90.0f, 0.0f));
	}

	// the skin with the eye mask; set here, since the mesh keeps its imported material
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Skin(TEXT("/Game/Monster/ShotFear/M_ShotFear.M_ShotFear"));

	if (Skin.Succeeded())
	{
		GetMesh()->SetMaterial(0, Skin.Object);
	}

	// a copy of the body a hair larger, drawn as faint green haze. It takes the body's pose every frame
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Aura(TEXT("/Game/Monster/ShotFear/M_ShotFearAura.M_ShotFearAura"));
	AuraMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("AuraMesh"));
	AuraMesh->SetupAttachment(GetMesh());
	AuraMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	AuraMesh->SetCastShadow(false);
	AuraMesh->SetGenerateOverlapEvents(false);

	if (BodyMesh.Succeeded())
	{
		AuraMesh->SetSkeletalMeshAsset(BodyMesh.Object);
	}

	if (Aura.Succeeded())
	{
		AuraMesh->SetMaterial(0, Aura.Object);
	}

	// green smoke from the six eyes and the mouth while hunting
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Wisp(TEXT("/Game/Monster/ShotFear/M_ShotFearWisp.M_ShotFearWisp"));

	if (Wisp.Succeeded())
	{
		WispMaterial = Wisp.Object;
	}

	WispSources = {
		FVector(9.6f, 55.7f, 194.5f), FVector(-9.6f, 55.7f, 194.5f),
		FVector(7.9f, 62.6f, 193.5f), FVector(-7.9f, 62.6f, 193.5f),
		FVector(6.2f, 71.0f, 189.3f), FVector(-6.2f, 71.0f, 189.3f),
		FVector(0.0f, 82.0f, 178.0f), FVector(4.0f, 76.0f, 179.0f), FVector(-4.0f, 76.0f, 179.0f) };

	// the animal pack's stag moves, baked to this body's proportions
	static ConstructorHelpers::FObjectFinder<UAnimSequence> RunAnim(TEXT("/Game/Monster/ShotFear/Anim/A_ShotFear_Run.A_ShotFear_Run"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> WalkAnim(TEXT("/Game/Monster/ShotFear/Anim/A_ShotFear_Walk.A_ShotFear_Walk"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> IdleAnim(TEXT("/Game/Monster/ShotFear/Anim/A_ShotFear_IdleLookAround.A_ShotFear_IdleLookAround"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> AttackAnim(TEXT("/Game/Monster/ShotFear/Anim/A_ShotFear_AntlersAttack.A_ShotFear_AntlersAttack"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> HitAnim(TEXT("/Game/Monster/ShotFear/Anim/A_ShotFear_GetHit.A_ShotFear_GetHit"));

	if (RunAnim.Succeeded()) MoveAnimation = RunAnim.Object;
	if (WalkAnim.Succeeded()) WalkAnimation = WalkAnim.Object;
	if (IdleAnim.Succeeded()) IdleAnimation = IdleAnim.Object;
	if (AttackAnim.Succeeded()) AttackAnimation = AttackAnim.Object;

	// 처형: 같은 뿔 공격으로 들이받아 뿔이 가장 낮을 때 멈추고, 그 뒤 들어 올리기·흔들기·내던지기는 목과 머리를 돌려서 합니다
	if (AttackAnim.Succeeded()) ExecuteAnimation = AttackAnim.Object;
	// 한 대에 체력 전부: 맞으면 바로 처형입니다
	AttackDamage = 100.0f;
	ExecuteAnimationRate = 1.0f;
	if (HitAnim.Succeeded()) HitReactAnimation = HitAnim.Object;
	static ConstructorHelpers::FObjectFinder<UAnimSequence> DeathAnim(TEXT("/Game/Monster/ShotFear/Anim/A_ShotFear_Death.A_ShotFear_Death"));
	if (DeathAnim.Succeeded()) DeathAnimation = DeathAnim.Object;

	// the antlers come down lowest a third of a second in; the front half swings them while the hind legs keep running
	AttackAnimationHitTime = 0.33f;
	AttackAnimationRate = 1.0f;
	AttackUpperBodyBone = TEXT("STAG_-Spine1");
	TouchAttackMargin = 60.0f;

	// the six black eyes on its texture glow red while hunting, through M_ShotFear
	bGlowingEyes = true;
	EyeLocation = FVector(0.0f, 62.0f, 192.0f);
	EyeGlowColor = FLinearColor(0.1f, 1.0f, 0.25f);

	// out in front of the muzzle, so it lights what the deer faces rather than the top of its own head
	EyeLightOffset = FVector(0.0f, 40.0f, -8.0f);

	// none of the person's spine, arms or legs: only the head and the jaw get worked on
	HeadBone = TEXT("STAG_-Head");
	JawBone = TEXT("STAG_-Jaw");
	JawHingeAxis = FVector::ZAxisVector;
	SpineBones.Reset();
	HeadStabilize = 0.3f;

	// lowers the head a little to charge while hunting
	HuntHeadDip = 18.0f;
	HuntNeckBones = { TEXT("STAG_-Neck"), TEXT("STAG_-Neck1"), TEXT("STAG_-Neck2") };

	// the stag's run and walk cover this much ground per second at a play rate of 1
	MoveAnimationSpeed = 650.0f;

	// charges 1.3 times as fast as the other monsters
	ChaseSpeed = 1345.0f;
	WalkAnimationSpeed = 170.0f;

	HitReactDuration = 0.5f;

	// the gallop leaves the ground; paused, it would hang in mid air
	bIdleWhenStoppedHunting = true;
}

void AShotFearMonster::BeginPlay()
{
	Super::BeginPlay();

	if (HasAuthority())
	{
		StutterSeed = FMath::Rand();
	}

	// the mesh's lower LODs are laid out differently on the texture, so the eye mask lands on the legs and the antlers
	// and the face doesn't sit where the smoke expects it. A smaller view (PIE, a far deer) picks them, so always draw the full one
	GetMesh()->SetForcedLOD(1);

	if (AuraMesh)
	{
		AuraMesh->SetForcedLOD(1);
	}

	if (AuraMesh && GetNetMode() != NM_DedicatedServer)
	{
		AuraMesh->SetLeaderPoseComponent(GetMesh());
		AuraMaterial = AuraMesh->CreateDynamicMaterialInstance(0);
		AuraMaterial->SetScalarParameterValue(TEXT("HaloIntensity"), AuraHalo);
		AuraMaterial->SetScalarParameterValue(TEXT("AuraIntensity"), 0.0f);
		AuraMesh->SetVisibility(false);
	}

	// a pool of smoke puffs, left in the world so they trail behind as the deer runs
	if (WispMaterial && GetNetMode() != NM_DedicatedServer)
	{
		Wisps.SetNum(WispMaxCount);

		for (FWisp& Puff : Wisps)
		{
			Puff.Material = UMaterialInstanceDynamic::Create(WispMaterial, this);
			Puff.Sprite = NewObject<UMaterialBillboardComponent>(this);
			Puff.Sprite->SetUsingAbsoluteLocation(true);
			Puff.Sprite->SetUsingAbsoluteRotation(true);
			Puff.Sprite->SetUsingAbsoluteScale(true);
			Puff.Sprite->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Puff.Sprite->CastShadow = false;
			Puff.Sprite->SetupAttachment(GetRootComponent());
			Puff.Sprite->AddElement(Puff.Material, nullptr, false, WispStartSize, WispStartSize, nullptr);
			Puff.Sprite->SetVisibility(false);
			Puff.Sprite->RegisterComponent();
			WispObjects.Add(Puff.Sprite);
			WispObjects.Add(Puff.Material);
		}
	}

	if (AuraMesh && GetNetMode() == NM_DedicatedServer)
	{
		AuraMesh->SetVisibility(false);
	}
}

void AShotFearMonster::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	// 죽은 몸은 쓰러진 채로 아무것도 하지 않습니다. 눈가의 초록 후광은 서 있던 머리 높이에 떠 있지 않게 끕니다
	if (IsDead())
	{
		if (AuraMesh && AuraMesh->IsVisible()) AuraMesh->SetVisibility(false);
		return;
	}

	// the haze shows only while hunting, fading in and out with the eyes. Hidden the rest of the time so it costs nothing
	if (AuraMaterial)
	{
		const bool bShow = EyeAlpha > KINDA_SMALL_NUMBER;
		AuraMesh->SetVisibility(bShow);

		if (bShow)
		{
			AuraMaterial->SetScalarParameterValue(TEXT("AuraIntensity"), EyeAlpha);
		}
	}

	UpdateWisps(DeltaTime);

	// 플레이어를 쫓을 때만 기괴한 움직임으로 서서히 바뀝니다. State는 복제돼서 모든 컴퓨터가 같이 바뀝니다
	const bool bChasing = GetState() == EMonsterState::Chase && !ExecuteVictim;
	ChaseCreepAlpha = FMath::FInterpTo(ChaseCreepAlpha, bChasing ? 1.0f : 0.0f, DeltaTime, ChaseCreepBlendSpeed);

	// 문간에서는 목을 내립니다. 들이받거나 앞발을 들고 일어서는 동안은 그 동작에 맡깁니다
	const float SqueezeHeight = GetSqueezeHeight();
	if (SqueezeHeight > 0.0f) DoorDipHeight = SqueezeHeight;
	const bool bDipForDoor = DoorNeckDip > 0.0f && SqueezeHeight > 0.0f && !IsPlayingAttack() && !ExecuteVictim && GetRearAlpha() <= 0.0f;
	DoorDipAlpha = FMath::FInterpTo(DoorDipAlpha, bDipForDoor ? 1.0f : 0.0f, DeltaTime, DoorDipSpeed);

	// 끊기며 돌진: 서버가 속도를 순간순간 바꿉니다. 위치는 원래대로 복제됩니다
	if (HasAuthority() && bChasing)
	{
		GetCharacterMovement()->MaxWalkSpeed = ChaseSpeed * GetChaseStutterScale();
	}
}

float AShotFearMonster::GetChaseStutterScale() const
{
	// 모든 컴퓨터가 같은 서버 시간과 같은 시드로 계산해서, 멈칫하는 순간이 화면마다 같습니다
	const AGameStateBase* GameState = GetWorld()->GetGameState();
	const double Now = GameState ? GameState->GetServerWorldTimeSeconds() : GetWorld()->GetTimeSeconds();
	const float Cycle = FMath::Max(ChaseStutterCycle, 0.1f);
	const int64 Index = FMath::FloorToInt64(Now / Cycle);
	const float Into = static_cast<float>(Now - Index * Cycle);
	const FRandomStream Rng(HashCombine(GetTypeHash(StutterSeed), GetTypeHash(Index)));
	const float Hitch = FMath::Clamp(Rng.FRandRange(ChaseHitchTime.X, ChaseHitchTime.Y), 0.0f, Cycle * 0.8f);

	// 한 주기의 끝에서 멈칫하고, 나머지는 평균 속도가 ChaseSpeed가 되도록 더 빨리 달립니다
	if (Into >= Cycle - Hitch)
	{
		return ChaseHitchSpeed;
	}
	return (Cycle - Hitch * ChaseHitchSpeed) / FMath::Max(Cycle - Hitch, KINDA_SMALL_NUMBER);
}

float AShotFearMonster::GetMoveAnimationRateScale() const
{
	if (ChaseCreepAlpha <= KINDA_SMALL_NUMBER || GetState() != EMonsterState::Chase)
	{
		return 1.0f;
	}
	// 멈칫하는 동안 달리기 모션을 얼려서 몸이 툭 멈췄다가 다시 튀어나가게 합니다
	const float Scale = GetChaseStutterScale() <= ChaseHitchSpeed + KINDA_SMALL_NUMBER ? 0.0f : 1.0f;
	return FMath::Lerp(1.0f, Scale, ChaseCreepAlpha);
}

void AShotFearMonster::ApplyChaseCreepPose(TArray<FTransform>& Pose)
{
	USkeletalMeshComponent* Body = GetMesh();
	// 문간에서는 목이 옆벽을 뚫지 않도록 꿈틀거림이 잦아듭니다
	const float Creep = ChaseCreepAlpha * (1.0f - DoorDipAlpha);
	if (Creep <= KINDA_SMALL_NUMBER || !Body || !Body->GetSkeletalMeshAsset())
	{
		return;
	}
	const int32 Head = Body->GetBoneIndex(HeadBone);
	if (!Pose.IsValidIndex(Head))
	{
		return;
	}
	const FReferenceSkeleton& Skeleton = Body->GetSkeletalMeshAsset()->GetRefSkeleton();
	const float Now = GetWorld()->GetTimeSeconds();

	// 목(가슴과 머리 사이): 목뼈마다 박자를 조금씩 밀어서 뱀처럼 좌우·위아래로 크게 꿈틀대고, 가끔 목 전체가
	// 마디마다 반대로 꺾여 지그재그로 부러진 것처럼 접혔다가 잠시 버티고 돌아옵니다.
	// 몸은 +Y를 보고 +X가 왼쪽이라 Z축 회전이 좌우, X축 회전이 위아래입니다. 머리는 이 다음에 플레이어 쪽으로 다시 고정합니다
	if (Now >= NextNeckJerkTime && HuntNeckBones.Num() > 0)
	{
		NeckJerkStart = Now;
		NeckJerkHoldTime = FMath::FRandRange(ChaseNeckJerkHold.X, ChaseNeckJerkHold.Y);
		// 위아래로 접힐지, 옆으로 꺾일지, 비스듬히 꺾일지 고릅니다
		const float Angle = FMath::FRandRange(0.0f, 2.0f * PI);
		NeckJerkDirection = FVector2D(FMath::Cos(Angle), FMath::Sin(Angle));
		NeckJerkScales.SetNum(HuntNeckBones.Num());
		for (float& Scale : NeckJerkScales) Scale = FMath::FRandRange(0.6f, 1.0f);
		NextNeckJerkTime = Now + NeckJerkHoldTime + FMath::FRandRange(ChaseNeckJerkInterval.X, ChaseNeckJerkInterval.Y);
	}
	const float SinceJerk = Now - NeckJerkStart;
	const float JerkSnap = 0.04f;
	const float JerkRelease = 0.15f;
	float Jerk = 0.0f;
	if (SinceJerk < JerkSnap) Jerk = SinceJerk / JerkSnap;
	else if (SinceJerk < JerkSnap + NeckJerkHoldTime) Jerk = 1.0f;
	else if (SinceJerk < JerkSnap + NeckJerkHoldTime + JerkRelease) Jerk = 1.0f - FMath::SmoothStep(0.0f, JerkRelease, SinceJerk - JerkSnap - NeckJerkHoldTime);

	for (int32 Index = 0; Index < HuntNeckBones.Num(); ++Index)
	{
		const int32 Neck = Body->GetBoneIndex(HuntNeckBones[Index]);
		if (!Pose.IsValidIndex(Neck)) continue;
		const float Phase = Now * ChaseNeckSwayRate * 2.0f * PI - Index * 1.3f;
		float Yaw = ChaseNeckSwayAngle * FMath::Sin(Phase);
		float Pitch = ChaseNeckSwayAngle * 0.6f * FMath::Sin(Phase * 1.7f + 0.8f);
		if (Jerk > 0.0f)
		{
			// 이웃한 마디끼리 반대로 꺾어서 지그재그로 부러진 목이 됩니다
			const float Sign = Index % 2 == 0 ? 1.0f : -1.0f;
			const float Scale = NeckJerkScales.IsValidIndex(Index) ? NeckJerkScales[Index] : 1.0f;
			Yaw += ChaseNeckJerkAngle * NeckJerkDirection.X * Sign * Scale * Jerk;
			Pitch += ChaseNeckJerkAngle * NeckJerkDirection.Y * Sign * Scale * Jerk;
		}
		const FQuat Turn = FQuat(FVector::ZAxisVector, FMath::DegreesToRadians(Yaw * Creep)) * FQuat(FVector::XAxisVector, FMath::DegreesToRadians(Pitch * Creep));
		const FTransform NeckBefore = Pose[Neck];
		Pose[Neck].SetRotation((Turn * NeckBefore.GetRotation()).GetNormalized());
		CarryPoseChildren(Skeleton, Pose, Neck, NeckBefore);
	}

	const FTransform Before = Pose[Head];
	const FQuat RestRotation = GetRestComponentTransform(Skeleton, Head).GetRotation();

	// 머리 고정: 몸이 출렁이며 달려도 머리는 쫓는 플레이어(복제되는 목표 위치) 쪽을 향한 채 흔들리지 않습니다. 몸은 +Y를 봅니다
	FVector Look = FVector::YAxisVector;
	if (bHasDebugTarget)
	{
		const FTransform Component = Body->GetComponentTransform();
		const FVector HeadAt = Component.TransformPosition(Before.GetLocation());
		const FVector Wanted = Component.InverseTransformVectorNoScale(FVector(DebugTargetLocation) + FVector(0.0f, 0.0f, 60.0f) - HeadAt).GetSafeNormal();
		if (!Wanted.IsNearlyZero())
		{
			// 너무 뒤를 보지 않도록 정면에서 ChaseHeadLockMaxAngle까지만 돌립니다
			const float Angle = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(Wanted, FVector::YAxisVector), -1.0f, 1.0f)));
			const float Keep = Angle > ChaseHeadLockMaxAngle ? ChaseHeadLockMaxAngle / Angle : 1.0f;
			Look = FQuat::Slerp(FQuat::Identity, FQuat::FindBetweenNormals(FVector::YAxisVector, Wanted), Keep).RotateVector(FVector::YAxisVector);
		}
	}
	FQuat Locked = FQuat::FindBetweenNormals(FVector::YAxisVector, Look) * RestRotation;

	// 가끔 고개가 옆으로 확 꺾였다가 잠시 버티고 홱 돌아옵니다
	if (Now >= NextHeadTiltTime)
	{
		HeadTiltStart = Now;
		HeadTiltHoldTime = FMath::FRandRange(ChaseHeadTiltHold.X, ChaseHeadTiltHold.Y);
		HeadTiltSign = FMath::RandBool() ? 1.0f : -1.0f;
		NextHeadTiltTime = Now + HeadTiltHoldTime + FMath::FRandRange(ChaseHeadTiltInterval.X, ChaseHeadTiltInterval.Y);
	}
	const float SinceTilt = Now - HeadTiltStart;
	const float SnapIn = 0.06f;
	const float SnapOut = 0.1f;
	float Tilt = 0.0f;
	if (SinceTilt < SnapIn) Tilt = SinceTilt / SnapIn;
	else if (SinceTilt < SnapIn + HeadTiltHoldTime) Tilt = 1.0f;
	else if (SinceTilt < SnapIn + HeadTiltHoldTime + SnapOut) Tilt = 1.0f - (SinceTilt - SnapIn - HeadTiltHoldTime) / SnapOut;
	if (Tilt > 0.0f)
	{
		Locked = FQuat(Look, FMath::DegreesToRadians(ChaseHeadTiltAngle * HeadTiltSign * Tilt)) * Locked;
	}

	Pose[Head].SetRotation(FQuat::Slerp(Before.GetRotation(), Locked, Creep).GetNormalized());
	CarryPoseChildren(Skeleton, Pose, Head, Before);
}

void AShotFearMonster::ApplyDuckPose(TArray<FTransform>& Pose)
{
	if (DoorNeckDip <= 0.0f)
	{
		Super::ApplyDuckPose(Pose);
		return;
	}
	USkeletalMeshComponent* Body = GetMesh();
	const int32 Head = Body->GetBoneIndex(HeadBone);
	if (DoorDipAlpha < 0.01f || !Pose.IsValidIndex(Head) || !Body->GetSkeletalMeshAsset()) return;
	const FReferenceSkeleton& Skeleton = Body->GetSkeletalMeshAsset()->GetRefSkeleton();
	const FTransform HeadRest = GetRestComponentTransform(Skeleton, Head);

	// 달리기 동작은 앞몸을 들고 1m 넘게 뛰어오르므로, 문간에서는 몸을 수평으로 되돌리고 뛰어오른 만큼 내려 땅에 붙어 달리게 합니다.
	// 발이 땅을 파고들 만큼은 내리지 않습니다
	if (const int32 Pelvis = Body->GetBoneIndex(TEXT("STAG_-Pelvis")); Pose.IsValidIndex(Pelvis))
	{
		const int32 Chest = Body->GetBoneIndex(TEXT("STAG_-Neck"));
		if (Pose.IsValidIndex(Chest))
		{
			auto GetSlope = [](const FVector& Back, const FVector& Front) { return FMath::Atan2(Front.Z - Back.Z, Front.Y - Back.Y); };
			const float RestSlope = GetSlope(GetRestComponentTransform(Skeleton, Pelvis).GetLocation(), GetRestComponentTransform(Skeleton, Chest).GetLocation());
			const float Lift = FMath::UnwindRadians(GetSlope(Pose[Pelvis].GetLocation(), Pose[Chest].GetLocation()) - RestSlope);
			if (Lift > 0.0f) TurnPoseBone(Skeleton, Pose, Pelvis, FQuat(FVector::XAxisVector, -Lift * DoorDipAlpha));
		}
		float Leap = static_cast<float>(Pose[Pelvis].GetLocation().Z - GetRestComponentTransform(Skeleton, Pelvis).GetLocation().Z);
		for (const TCHAR* Name : { TEXT("STAG_-L-Hand"), TEXT("STAG_-R-Hand"), TEXT("STAG_-L-Foot"), TEXT("STAG_-R-Foot") })
		{
			const int32 Foot = Body->GetBoneIndex(Name);
			if (Pose.IsValidIndex(Foot)) Leap = FMath::Min(Leap, static_cast<float>(Pose[Foot].GetLocation().Z));
		}
		if (Leap > 0.0f)
			for (FTransform& Bone : Pose) Bone.AddToTranslation(FVector(0.0f, 0.0f, -Leap * DoorDipAlpha));
	}

	// 뿔에서 가장 높이 올라오는 점들입니다(기본 자세 기준). 좌우가 같아서 한쪽만 봅니다
	const FVector AntlerPoints[] = { FVector(37.4f, 19.2f, 237.6f), FVector(25.1f, 54.7f, 218.0f), FVector(0.0f, 71.1f, 195.1f) };

	// 도약하며 뒤로 젖힌 목을 기본 자세로 먼저 되돌립니다. 그래야 숙인 만큼 실제로 내려갑니다
	for (const FName& Name : HuntNeckBones)
	{
		const int32 Neck = Body->GetBoneIndex(Name);
		if (!Pose.IsValidIndex(Neck)) continue;
		const FTransform Before = Pose[Neck];
		Pose[Neck].SetRotation(FQuat::Slerp(Before.GetRotation(), GetRestComponentTransform(Skeleton, Neck).GetRotation(), DoorDipAlpha).GetNormalized());
		CarryPoseChildren(Skeleton, Pose, Neck, Before);
	}

	// Amount만큼 숙인 자세. 몸은 +Y를 보므로 X축으로 음수만큼 돌리면 앞쪽이 내려갑니다
	auto Dip = [&](TArray<FTransform>& Out, float Amount)
	{
		const FQuat Bend(FVector::XAxisVector, -FMath::DegreesToRadians(DoorNeckDip * Amount / FMath::Max(HuntNeckBones.Num(), 1)));
		for (const FName& Name : HuntNeckBones)
		{
			const int32 Neck = Body->GetBoneIndex(Name);
			if (Out.IsValidIndex(Neck)) TurnPoseBone(Skeleton, Out, Neck, Bend);
		}
		// 머리는 목을 따라 돌아간 만큼과 상관없이 앞을 보고, 뿔이 앞장서도록 숙입니다
		const FTransform Before = Out[Head];
		const FQuat Tipped = FQuat(FVector::XAxisVector, -FMath::DegreesToRadians(DoorHeadDip * Amount)) * HeadRest.GetRotation();
		Out[Head].SetRotation(FQuat::Slerp(Pose[Head].GetRotation(), Tipped, DoorDipAlpha).GetNormalized());
		CarryPoseChildren(Skeleton, Out, Head, Before);
	};
	auto GetAntlerTop = [&](const TArray<FTransform>& Posed)
	{
		float Top = -UE_BIG_NUMBER;
		for (const FVector& Point : AntlerPoints)
			Top = FMath::Max(Top, static_cast<float>(Posed[Head].TransformPosition(HeadRest.InverseTransformPosition(Point)).Z));
		return Top;
	};

	// 뿔이 문틀 아래로 들어가는 가장 작은 각도를 찾습니다. 끝까지 숙여도 모자라면 끝까지 숙입니다
	const float Limit = DoorDipHeight / FMath::Max(Body->GetComponentScale().Z, KINDA_SMALL_NUMBER);
	float Low = 0.0f;
	float High = 1.0f;
	for (int32 Step = 0; Step < 6; ++Step)
	{
		const float Middle = (Low + High) * 0.5f;
		TArray<FTransform> Test = Pose;
		Dip(Test, Middle);
		(GetAntlerTop(Test) > Limit ? Low : High) = Middle;
	}
	TArray<FTransform> Result = Pose;
	Dip(Result, High * DoorDipAlpha);
	Pose = MoveTemp(Result);
}

void AShotFearMonster::ApplyChasePose(TArray<FTransform>& Pose)
{
	ApplyChaseCreepPose(Pose);
	ApplyRearPose(Pose);
}

float AShotFearMonster::GetRearAlpha() const
{
	const float Now = GetWorld()->GetTimeSeconds();
	const float Since = Now - RearStartTime;
	if (Since < 0.0f || Since >= GetRearDuration())
	{
		return 0.0f;
	}

	float Alpha = FMath::SmoothStep(0.0f, FMath::Max(RearRiseTime, KINDA_SMALL_NUMBER), Since)
		* (1.0f - FMath::SmoothStep(RearRiseTime + RearHoldTime, GetRearDuration(), Since));

	// a second shot brings it down early from wherever it was
	if (RearCancelTime >= RearStartTime)
	{
		Alpha *= 1.0f - FMath::SmoothStep(RearCancelTime, RearCancelTime + RearCancelDropTime, Now);
	}
	return Alpha;
}

void AShotFearMonster::OnRep_RearCount()
{
	RearStartTime = GetWorld()->GetTimeSeconds();

	if (RearSound && GetNetMode() != NM_DedicatedServer && GetMesh())
	{
		USoundAttenuation* Attenuation = NewObject<USoundAttenuation>(GetTransientPackage());
		Attenuation->Attenuation = USoundSourceSubsystem::MakeAttenuation(RearSoundRadius);
		UGameplayStatics::SpawnSoundAttached(RearSound, GetMesh(), HeadBone, FVector::ZeroVector, EAttachLocation::SnapToTarget, true,
			1.0f, 1.0f, 0.0f, Attenuation);
	}
}

void AShotFearMonster::OnRep_RearCancelCount()
{
	RearCancelTime = GetWorld()->GetTimeSeconds();
}

void AShotFearMonster::ApplyRearPose(TArray<FTransform>& Pose)
{
	USkeletalMeshComponent* Body = GetMesh();
	const float Alpha = GetRearAlpha();
	if (Alpha <= KINDA_SMALL_NUMBER || !Body || !Body->GetSkeletalMeshAsset())
	{
		return;
	}
	const FReferenceSkeleton& Skeleton = Body->GetSkeletalMeshAsset()->GetRefSkeleton();
	const float Since = GetWorld()->GetTimeSeconds() - RearStartTime;
	auto Turn = [&](FName Name, const FVector& Axis, float Degrees)
	{
		const int32 Bone = Body->GetBoneIndex(Name);
		if (Pose.IsValidIndex(Bone) && !FMath::IsNearlyZero(Degrees))
		{
			TurnPoseBone(Skeleton, Pose, Bone, FQuat(Axis, FMath::DegreesToRadians(Degrees)));
		}
	};

	// 몸은 +Y를 보고 +X가 왼쪽이라, X축으로 양수만큼 돌리면 앞쪽이 들립니다. 다리와 목은 몸을 세우기 전 자세에서 먼저 돌리고, 몸을 세울 때 함께 딸려 갑니다

	// 앞다리: 윗다리는 앞으로 들고 무릎은 뒤로 접은 채, 양쪽이 번갈아 허공을 휘젓습니다
	const float KickPhase = Since * RearKickRate * 2.0f * PI;
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const FString Prefix = Side == 0 ? TEXT("STAG_-L-") : TEXT("STAG_-R-");
		const float Kick = FMath::Sin(KickPhase + Side * PI);
		Turn(FName(Prefix + TEXT("UpperArm")), FVector::XAxisVector, (RearUpperLegLift + RearKickAngle * Kick) * Alpha);
		Turn(FName(Prefix + TEXT("Forearm")), FVector::XAxisVector, -(RearKneeFold + RearKickAngle * 0.8f * FMath::Sin(KickPhase + Side * PI + 0.9f)) * Alpha);
	}

	// 목과 머리: 몸과 함께 뒤로 넘어가지 않게 앞으로 숙이고, 마디마다 박자를 밀어 좌우·위아래로 휘두릅니다
	TArray<FName> Thrash = HuntNeckBones;
	Thrash.Add(HeadBone);
	const float ThrashPhase = Since * RearThrashRate * 2.0f * PI;
	for (int32 Index = 0; Index < Thrash.Num(); ++Index)
	{
		const bool bHead = Index == Thrash.Num() - 1;
		const float Bend = bHead ? 0.0f : -RearNeckBend / FMath::Max(Thrash.Num() - 1, 1);
		const float Phase = ThrashPhase - Index * 0.9f;
		const float Scale = bHead ? 1.4f : 1.0f;
		Turn(Thrash[Index], FVector::ZAxisVector, RearThrashAngle * Scale * FMath::Sin(Phase) * Alpha);
		Turn(Thrash[Index], FVector::XAxisVector, (Bend + RearThrashAngle * 0.6f * Scale * FMath::Sin(Phase * 1.6f + 0.7f)) * Alpha);
	}

	// 몸 전체를 엉덩이(골반)를 축으로 세우고, 뒷다리는 반대로 돌려 원래 땅을 디딘 그대로 둡니다
	const float Pitch = RearPitch * Alpha;
	Turn(TEXT("STAG_-Pelvis"), FVector::XAxisVector, Pitch);
	Turn(TEXT("STAG_-L-Thigh"), FVector::XAxisVector, -Pitch);
	Turn(TEXT("STAG_-R-Thigh"), FVector::XAxisVector, -Pitch);
}

void AShotFearMonster::UpdateWisps(float DeltaTime)
{
	if (Wisps.Num() == 0 || WispSources.Num() == 0)
	{
		return;
	}

	// the sources ride on the head: from the rest pose into the head's space, then out to where the head is now
	const USkeletalMeshComponent* Body = GetMesh();
	const int32 Head = Body->GetBoneIndex(HeadBone);

	if (Head == INDEX_NONE)
	{
		return;
	}

	FTransform HeadRest = FTransform::Identity;
	const FReferenceSkeleton& Skeleton = Body->GetSkeletalMeshAsset()->GetRefSkeleton();

	for (int32 Bone = Head; Bone != INDEX_NONE; Bone = Skeleton.GetParentIndex(Bone))
	{
		HeadRest = HeadRest * Skeleton.GetRefBonePose()[Bone];
	}

	// the head as drawn, after the hunting dip and the other adjustments made once the animation is done.
	// Reading the bone off the mesh can give the pose from before them, depending on when the animation finishes,
	// which put the smoke above the lowered face
	const FTransform HeadNow = LastAnimatedPose.IsValidIndex(Head)
		? LastAnimatedPose[Head] * Body->GetComponentTransform()
		: Body->GetSocketTransform(HeadBone);

	// the puffs are carried with the head, turning with it as well as moving, so they stay round the eyes and the mouth.
	// Only following its movement left them behind whenever the head nodded or turned while running, and they showed up over the crown
	const FTransform HeadLast = bHasWispHeadLocation ? LastWispHead : HeadNow;
	LastWispHead = HeadNow;
	bHasWispHeadLocation = true;

	// new puffs, as many as the hunt asks for this frame. 처형당하는 플레이어 본인 화면에서는 눈앞을 가리지 않게 새로 만들지 않습니다
	const APawn* Caught = ExecuteVictim;
	const ADimhallowCharacter* CaughtPlayer = Cast<ADimhallowCharacter>(Caught);
	const bool bVictimView = CaughtPlayer && CaughtPlayer->GetFirstPersonViewer();
	WispSpawnDebt += bVictimView ? 0.0f : WispRate * EyeAlpha * DeltaTime;

	for (FWisp& Puff : Wisps)
	{
		if (WispSpawnDebt < 1.0f)
		{
			break;
		}

		if (Puff.bAlive)
		{
			continue;
		}

		const FVector& Source = WispSources[FMath::RandRange(0, WispSources.Num() - 1)];
		const FVector Start = HeadNow.TransformPosition(HeadRest.InverseTransformPosition(Source));
		const FVector2D Drift = FVector2D(FMath::FRandRange(-1.0f, 1.0f), FMath::FRandRange(-1.0f, 1.0f)) * WispDriftSpeed;

		Puff.bAlive = true;
		Puff.Age = 0.0f;
		Puff.StartFrame = FMath::FRandRange(0.0f, 64.0f);
		Puff.Material->SetScalarParameterValue(TEXT("Rotation"), FMath::FRandRange(0.0f, UE_TWO_PI));
		Puff.Velocity = FVector(Drift.X, Drift.Y, WispRiseSpeed * FMath::FRandRange(0.7f, 1.3f));
		Puff.Sprite->SetWorldLocation(Start);
		Puff.Sprite->SetVisibility(true);
		WispSpawnDebt -= 1.0f;
	}

	// no free puff left: drop what's owed rather than bursting later
	WispSpawnDebt = FMath::Min(WispSpawnDebt, 1.0f);

	// rise, slow down, swell and fade
	for (FWisp& Puff : Wisps)
	{
		if (!Puff.bAlive)
		{
			continue;
		}

		Puff.Age += DeltaTime;
		const float Life = Puff.Age / WispLifetime;

		if (Life >= 1.0f)
		{
			Puff.bAlive = false;
			Puff.Sprite->SetVisibility(false);
			continue;
		}

		const FVector Position = Puff.Sprite->GetComponentLocation();
		const FVector Carried = HeadNow.TransformPosition(HeadLast.InverseTransformPosition(Position));
		Puff.Sprite->SetWorldLocation(FMath::Lerp(Position, Carried, WispFollow) + Puff.Velocity * DeltaTime);
		Puff.Velocity *= FMath::Exp(-0.8f * DeltaTime);

		// visible almost at once, so the smoke is seen leaving the eyes and the mouth rather than only once it has risen
		const float Fade = FMath::SmoothStep(0.0f, 0.05f, Life) * (1.0f - FMath::SmoothStep(0.4f, 1.0f, Life));
		Puff.Material->SetScalarParameterValue(TEXT("Fade"), Fade);
		Puff.Material->SetScalarParameterValue(TEXT("Frame"), FMath::Fmod(Puff.StartFrame + Puff.Age * WispFrameRate, 64.0f));

		const float Size = FMath::Lerp(WispStartSize, WispEndSize, FMath::Sqrt(Life));

		if (Puff.Sprite->Elements.Num() > 0)
		{
			Puff.Sprite->Elements[0].BaseSizeX = Size;
			Puff.Sprite->Elements[0].BaseSizeY = Size;
			Puff.Sprite->MarkRenderStateDirty();
		}
	}
}

void AShotFearMonster::UpdateState()
{
	const float Now = GetWorld()->GetTimeSeconds();

	// keep running until we're far enough from where we were hit, or have run for long enough
	if (GetState() == EMonsterState::Flee)
	{
		// stand still through the flinch; the timer starts the run
		if (GetWorld()->GetTimerManager().IsTimerActive(FleeStartTimer))
		{
			return;
		}

		const bool bFarEnough = FVector::Dist2D(GetActorLocation(), FleeOrigin) >= FleeDistance;
		const bool bTimedOut = Now - FleeStartTime >= FleeMaxDuration;

		if (!bFarEnough && !bTimedOut)
		{
			if (!IsMoving())
			{
				FleeStep();
			}
			else if (FVector Goal; GetMoveGoal(Goal))
			{
				// 한 구간 끝에 닿아 멈추기 전에 다음 구간을 이어 줍니다. 기준은 남은 시간이라(판단 간격이나 한 프레임 중 긴 쪽만큼 더 일찍),
				// 프레임이 낮은 컴퓨터에서도 멈췄다 다시 달리지 않습니다
				const float Speed = FMath::Max(GetVelocity().Size2D(), 100.0f);
				const float Step = FMath::Max(PerceptionInterval, GetWorld()->GetDeltaSeconds());
				if (FVector::Dist2D(GetActorLocation(), Goal) < Speed * (FleeChainLeadTime + Step))
				{
					FleeStep();
				}
			}

			return;
		}
	}

	UpdateSeenPlayers();

	// attacks always play out in full, unless we're hit
	if (IsAttacking())
	{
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

void AShotFearMonster::ScareByShout(UWorld* World, const AActor* Shouter)
{
	if (!World || !Shouter) return;
	for (TActorIterator<AShotFearMonster> It(World); It; ++It)
	{
		AShotFearMonster* Deer = *It;
		if (!Deer->HasAuthority() || Deer->IsDead() || Deer->ShoutHearRadius <= 0.0f) continue;
		if (FVector::DistSquared(Deer->GetActorLocation(), Shouter->GetActorLocation()) > FMath::Square(Deer->ShoutHearRadius)) continue;
		// 이미 도망치는 중이면 그대로 둡니다. 계속 소리 질러도 같은 자리에서 다시 일어서지 않습니다
		if (Deer->GetState() == EMonsterState::Flee) continue;
		UE_LOG(LogDimhallow, Log, TEXT("[ShotFear][Server] %s flees from %s's shout"), *Deer->GetName(), *GetNameSafe(Shouter));
		if (Deer->IsAttacking()) Deer->CancelAttack();
		Deer->StartFright(Shouter->GetActorLocation());
	}
}

void AShotFearMonster::OnHit(float Damage, AController* EventInstigator, AActor* DamageCauser)
{
	Super::OnHit(Damage, EventInstigator, DamageCauser);
	if (IsDead()) return;
	// 맞으면 때린 쪽을 보고 뒷다리로 일어섭니다. 이미 일어서 있거나 막 일어섰다 내려왔으면 다시 하지 않습니다
	const float Now = GetWorld()->GetTimeSeconds();
	if (RearHoldTime + RearRiseTime <= 0.0f || Now - RearStartTime < RearCooldown) return;
	++RearCount;
	OnRep_RearCount();
	// 일어섰다 내려올 때까지 멈춰 있습니다
	StunFor(GetRearDuration());
	const AActor* Hitter = EventInstigator && EventInstigator->GetPawn() ? EventInstigator->GetPawn() : DamageCauser;
	const FVector ToHitter = Hitter ? (Hitter->GetActorLocation() - GetActorLocation()).GetSafeNormal2D() : FVector::ZeroVector;
	if (!ToHitter.IsNearlyZero()) SetActorRotation(FRotator(0.0f, ToHitter.Rotation().Yaw, 0.0f));
}

void AShotFearMonster::TestShowHitReactionAt(float Since)
{
	Super::TestShowHitReactionAt(Since);
	if (RearStartTime > -100.0f) RearStartTime = GetWorld()->GetTimeSeconds() - Since;
	UE_LOG(LogDimhallow, Log, TEXT("[Test] %s rear start %.2f, alpha %.2f, rears %d"), *GetName(), RearStartTime, GetRearAlpha(), RearCount);
}

void AShotFearMonster::StartFright(const FVector& From)
{
	FleeOrigin = From;
	FleeStartTime = GetWorld()->GetTimeSeconds();

	// forget who we were after. They start over if we see them again
	ChaseTarget = nullptr;
	SeenPlayers.Empty();

	ClearDebugTarget();

	// being hit again while fleeing starts a new run from the new attacker
	SetState(EMonsterState::Flee);
	StopMove();

	// flinch first, then run
	StartHitReact();

	// the first shot in a while stands it up on its hind legs facing the shooter; a shot while it is up brings it straight down to run
	const float Now = GetWorld()->GetTimeSeconds();
	const bool bRearing = Now - RearStartTime < GetRearDuration() && RearCancelTime < RearStartTime;
	if (RearHoldTime + RearRiseTime > 0.0f && Now - RearStartTime >= RearCooldown)
	{
		++RearCount;
		OnRep_RearCount();

		const FVector ToShooter = (FleeOrigin - GetActorLocation()).GetSafeNormal2D();
		if (!ToShooter.IsNearlyZero())
		{
			SetActorRotation(FRotator(0.0f, ToShooter.Rotation().Yaw, 0.0f));
		}

		GetWorld()->GetTimerManager().SetTimer(FleeStartTimer, this, &AShotFearMonster::FleeStep, GetRearDuration(), false);
	}
	else if (bRearing)
	{
		++RearCancelCount;
		OnRep_RearCancelCount();
		GetWorld()->GetTimerManager().SetTimer(FleeStartTimer, this, &AShotFearMonster::FleeStep, RearCancelDropTime, false);
	}
	else if (HitReactAnimation && HitReactDuration > 0.0f)
	{
		GetWorld()->GetTimerManager().SetTimer(FleeStartTimer, this, &AShotFearMonster::FleeStep, HitReactDuration, false);
	}
	else
	{
		FleeStep();
	}
}

void AShotFearMonster::UpdateSeenPlayers()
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

void AShotFearMonster::FleeStep()
{
	// a flinch timer can outlast the flight, such as when the round ends
	if (GetState() != EMonsterState::Flee)
	{
		return;
	}

	FVector AwayDirection = (GetActorLocation() - FleeOrigin).GetSafeNormal2D();

	if (AwayDirection.IsNearlyZero())
	{
		// hit from right on top of us, so any way out will do
		AwayDirection = -GetActorForwardVector().GetSafeNormal2D();
	}

	// run straight away if possible, otherwise turn further and further to either side. Shorter legs are a last resort for tight spots
	static const float YawOffsets[] = { 0.0f, 30.0f, -30.0f, 60.0f, -60.0f, 90.0f, -90.0f, 135.0f, -135.0f };
	static const float DistanceScales[] = { 1.0f, 0.5f };

	for (const float DistanceScale : DistanceScales)
	{
		for (const float YawOffset : YawOffsets)
		{
			FVector Goal = GetActorLocation() + AwayDirection.RotateAngleAxis(YawOffset, FVector::UpVector) * FleeStepDistance * DistanceScale;

			if (ProjectToNav(Goal) && MoveToward(Goal, FleeSpeed))
			{
				return;
			}
		}
	}
}

FVector AShotFearMonster::GetAntlerHoldLocation() const
{
	// 기본 자세에서 정한 뿔 지점을 머리뼈 기준으로 바꿔 두고, 지금 머리 위치에 붙여 따라가게 합니다
	const USkeletalMeshComponent* Body = GetMesh();
	const int32 Head = Body && Body->GetSkeletalMeshAsset() ? Body->GetBoneIndex(HeadBone) : INDEX_NONE;
	if (Head == INDEX_NONE)
	{
		return GetActorLocation() + GetActorForwardVector() * VictimBodyClearance;
	}
	const FTransform RefHead = GetRefComponentTransform(Body->GetSkeletalMeshAsset()->GetRefSkeleton(), Head);
	const FVector InHead = RefHead.InverseTransformPosition(AntlerHoldPoint);
	return Body->GetSocketTransform(HeadBone, RTS_World).TransformPosition(InHead);
}

FVector AShotFearMonster::GetHangLocation(const ADimhallowCharacter* Victim) const
{
	FVector Location = GetAntlerHoldLocation() - FVector(0.0f, 0.0f, VictimHangDrop);
	const FVector Eyes = Victim ? Victim->GetPawnViewLocation() - Victim->GetActorLocation() : FVector(0.0f, 0.0f, 64.0f);

	// 사슴 몸 가운데에서 옆으로 너무 가까우면 앞으로 밀어 냅니다. 몸속에 파묻히지 않게 합니다
	const FVector Center = GetActorLocation();
	FVector Out = (Location - Center).GetSafeNormal2D();
	if (Out.IsNearlyZero()) Out = GetActorForwardVector().GetSafeNormal2D();
	const float Flat = FVector::Dist2D(Location, Center);
	if (Flat < VictimBodyClearance)
	{
		Location += Out * (VictimBodyClearance - Flat);
	}

	// 플레이어 눈(카메라)이 사슴 머리와 너무 가까우면 머리에서 멀어지는 쪽으로 밀어 냅니다. 화면에 머리 속이 보이지 않게 합니다
	const FVector HeadAt = GetMesh() ? GetMesh()->GetSocketLocation(HeadBone) : Center;
	const FVector EyeAt = Location + Eyes;
	const float EyeDistance = FVector::Dist(EyeAt, HeadAt);
	if (EyeDistance < VictimEyeClearance)
	{
		FVector Away = (EyeAt - HeadAt).GetSafeNormal();
		if (Away.IsNearlyZero()) Away = FVector::UpVector;
		Location += Away * (VictimEyeClearance - EyeDistance);
	}
	return Location;
}

void AShotFearMonster::UpdateExecutionHold()
{
	ADimhallowCharacter* Victim = Cast<ADimhallowCharacter>(ExecuteVictim);
	if (!Victim)
	{
		return;
	}

	// 모든 컴퓨터가 같은 시간표로 직접 놓습니다. 서버가 보낸 위치를 기다리면 흔드는 동안 뿔에서 어긋나 보입니다
	const float Time = GetExecuteTime();
	if (PlannedExecuteStart != ExecuteStartTime)
	{
		PlannedExecuteStart = ExecuteStartTime;
		// 잡는 순간 서버가 옮긴 위치는 다른 컴퓨터에 안 갈 수 있어서, 사슴의 위치·방향으로 모든 컴퓨터가 같게 정합니다
		const FVector Facing = GetActorForwardVector().GetSafeNormal2D();
		GrabLocation = GetActorLocation() + Facing * ExecuteHoldDistance;
		GrabLocation.Z = Victim->GetActorLocation().Z;
		GrabYaw = (-Facing).Rotation().Yaw;
		bTossPlanned = false;
		bVictimInHeadTaken = false;
	}

	FVector Location;
	if (Time < GetReleaseTime())
	{
		// 찌르는 동안에는 서 있던 자리 그대로 있고, 뿔이 박힌 뒤부터 뿔 위에 얹힌 채 따라갑니다.
		// 사슴이 고개를 숙여도 사람은 서 있던 높이보다 내려가지 않고, 뿔이 올라가야 같이 들립니다
		const FVector Hang = GetHangLocation(Victim);
		Location = FMath::Lerp(GrabLocation, Hang, FMath::SmoothStep(GoreTime, GoreTime + CarryBlendTime, Time));
		Location.Z = FMath::Max(Location.Z, GrabLocation.Z);
	}
	else
	{
		if (!bTossPlanned)
		{
			// 머리를 휘두르는 쪽(사슴의 오른쪽)으로 던집니다. 떨어질 자리는 바닥을 찾아 정합니다
			bTossPlanned = true;
			TossFrom = Victim->GetActorLocation();
			const FVector Side = GetActorRightVector().GetSafeNormal2D();
			FVector Land = GetActorLocation() + Side * TossDistance + GetActorForwardVector().GetSafeNormal2D() * 60.0f;
			FHitResult Floor;
			FCollisionQueryParams Params(SCENE_QUERY_STAT(DeerTossFloor), false, this);
			Params.AddIgnoredActor(Victim);
			const float HalfHeight = Victim->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
			if (GetWorld()->LineTraceSingleByChannel(Floor, Land + FVector(0.0f, 0.0f, 300.0f), Land - FVector(0.0f, 0.0f, 1000.0f), ECC_Visibility, Params))
			{
				Land.Z = Floor.ImpactPoint.Z + HalfHeight + 2.0f;
			}
			else
			{
				Land.Z = GetActorLocation().Z - GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + HalfHeight;
			}
			TossTo = Land;
		}

		// 포물선을 그리며 날아가 떨어집니다
		const float Flight = FMath::Clamp((Time - GetReleaseTime()) / FMath::Max(TossFlightTime, KINDA_SMALL_NUMBER), 0.0f, 1.0f);
		Location = FMath::Lerp(TossFrom, TossTo, Flight) + FVector(0.0f, 0.0f, TossArcHeight * 4.0f * Flight * (1.0f - Flight));
	}

	// 몸은 뿔에 박힌 채, 찔린 뒤로 사슴 머리가 실제로 돈 만큼 같이 돕니다(1인칭 시점도 머리에 붙어 있어 방향이 맞습니다).
	// 던져진 뒤에는 마지막 방향을 유지합니다
	const FQuat HeadNow = GetMesh() ? GetMesh()->GetSocketQuaternion(HeadBone) : GetActorQuat();
	if (Time < GoreTime)
	{
		HeadAtGore = HeadNow;
		HangYaw = GrabYaw;
	}
	else if (Time < GetReleaseTime())
	{
		// 찔린 순간 사슴 정면이던 방향을 머리 회전에 붙여 두고, 지금 그 방향이 수평으로 얼마나 돌았는지 잽니다.
		// 회전값에서 바로 좌우 각도를 뽑으면 고개를 많이 들었을 때 각도가 튈 수 있습니다
		const FVector GoreForward = GetActorForwardVector().GetSafeNormal2D();
		const FVector NowForward = (HeadNow * HeadAtGore.Inverse()).RotateVector(GoreForward).GetSafeNormal2D();
		if (!NowForward.IsNearlyZero())
		{
			HangYaw = GrabYaw + FMath::RadiansToDegrees(FMath::Atan2(
				FVector::CrossProduct(GoreForward, NowForward).Z, FVector::DotProduct(GoreForward, NowForward)));
		}
	}

	// 뿔 위에 완전히 걸친 뒤부터는 그 순간 머리뼈 기준 몸 위치·방향을 기억해 두고, 몸 전체를 머리에 통째로 붙여 같이 움직입니다.
	// 머리를 휘두르고 비틀면 몸도 그만큼 같이 휘둘리고, 1인칭 화면에서는 머리 정수리가 처음 모양 그대로 보입니다.
	// 몸은 머리에 바로 붙어 다른 사람이 보기에는 함께 움직입니다. 1인칭 시야 각도만 머리 회전을 VictimSwingLag만큼 늦게
	// 부드럽게 따라가서(GetVictimViewAnchor), 본인 화면에서는 머리가 먼저 휘둘리고 시야가 뒤늦게 끌려갑니다
	if (IsVictimViewSettled())
	{
		if (!bVictimInHeadTaken)
		{
			LaggedHead = HeadNow;
			VictimInHead = FTransform(FRotator(0.0f, HangYaw, 0.0f), Location).GetRelativeTransform(FTransform(HeadNow, GetVictimViewCentre()));
			bVictimInHeadTaken = true;
		}
		else
		{
			const float Follow = VictimSwingLag > KINDA_SMALL_NUMBER ? 1.0f - FMath::Exp(-GetWorld()->GetDeltaSeconds() / VictimSwingLag) : 1.0f;
			LaggedHead = FQuat::Slerp(LaggedHead, HeadNow, Follow).GetNormalized();
		}
		const FTransform OnHead = VictimInHead * FTransform(HeadNow, GetVictimViewCentre());
		HangYaw = OnHead.Rotator().Yaw;
		Victim->SetActorLocationAndRotation(OnHead.GetLocation(), OnHead.GetRotation(), false, nullptr, ETeleportType::TeleportPhysics);
		return;
	}
	Victim->SetActorLocationAndRotation(Location, FRotator(0.0f, HangYaw, 0.0f), false, nullptr, ETeleportType::TeleportPhysics);
}

void AShotFearMonster::ApplyExecutionPose(TArray<FTransform>& Pose)
{
	USkeletalMeshComponent* Body = GetMesh();
	if (!Body || !Body->GetSkeletalMeshAsset())
	{
		return;
	}

	const FReferenceSkeleton& Skeleton = Body->GetSkeletalMeshAsset()->GetRefSkeleton();
	const float Time = GetExecuteTime();

	float Pitch = 0.0f, Yaw = 0.0f;
	GetNeckTurn(Time, Pitch, Yaw);

	TArray<int32> Chain;
	for (const FName& Name : HuntNeckBones)
	{
		const int32 Bone = Body->GetBoneIndex(Name);
		if (Pose.IsValidIndex(Bone)) Chain.Add(Bone);
	}
	const int32 Head = Body->GetBoneIndex(HeadBone);
	if (Pose.IsValidIndex(Head)) Chain.Add(Head);
	if (Chain.Num() == 0 || Time < 0.0f)
	{
		return;
	}

	const float Lift = FMath::SmoothStep(GoreTime, GetShakeStartTime(), Time) * (1.0f - FMath::SmoothStep(GetReleaseTime(), GetLandTime(), Time));

	// 몸 앞쪽을 살짝 일으켜 세워(앞다리가 들림) 목을 억지로 세우지 않고도 플레이어를 들어 올립니다
	const int32 Rear = Body->GetBoneIndex(RearBone);
	if (Pose.IsValidIndex(Rear) && Lift > 0.0f)
	{
		TurnPoseBone(Skeleton, Pose, Rear, FQuat(FVector::XAxisVector, FMath::DegreesToRadians(RearAngle * Lift)));
	}

	// 목뼈에 나눠 젖혀 목이 앞으로 뻗은 채 들립니다. 머리뼈는 반대로 코끝을 숙여 뿔이 위가 아니라 앞(플레이어 가슴)을
	// 향하게 둡니다. 좌우 회전은 머리까지 함께 나눕니다. 위치는 옮기지 않아 늘어나지 않습니다
	const int32 NeckCount = Pose.IsValidIndex(Head) && Chain.Last() == Head ? Chain.Num() - 1 : Chain.Num();
	auto Weight = [this, NeckCount](int32 Index) { return 1.0f + LiftNeckBaseBias * (NeckCount - 1 - Index); };
	float WeightSum = 0.0f;
	for (int32 Index = 0; Index < NeckCount; ++Index) WeightSum += Weight(Index);

	const TArray<FTransform> Before = Pose;
	// 찌를 때는 머리만 크게 숙여 뿔이 앞을 향하게 하고, 들어 올리면서 들기용 숙임(LiftHeadTilt)으로 자연스럽게 넘어갑니다
	const float GoreIn = FMath::SmoothStep(0.0f, GoreTime * 0.8f, Time);
	const float HeadTilt = FMath::Lerp(GoreHeadTilt * GoreIn, LiftHeadTilt, Lift);
	auto ApplyNeck = [&](float LiftScale)
	{
		Pose = Before;
		// 젖히는 양(양수)만 줄이고 찌를 때 숙이는 양(음수)은 그대로 둡니다
		const float NeckPitch = Pitch > 0.0f ? Pitch * LiftScale : Pitch;
		// 1) 위아래: 목은 젖히고 머리는 숙입니다
		for (int32 Index = 0; Index < Chain.Num(); ++Index)
		{
			const bool bHead = Index >= NeckCount;
			const float PitchShare = bHead ? -HeadTilt : NeckPitch * Weight(Index) / FMath::Max(WeightSum, 1.0f);
			TurnPoseBone(Skeleton, Pose, Chain[Index], FQuat(FVector::XAxisVector, FMath::DegreesToRadians(PitchShare)));
		}
		// 2) 좌우: 지금 목이 뻗은 방향에 수직인 축으로 돌려 목 전체가 옆으로 기울며 휘둘리게 합니다.
		// 세운 목을 위쪽 축으로 돌리면 제자리에서 비틀리기만 해서 휘두르는 것처럼 보이지 않습니다.
		// 어깨 쪽 목뼈에 많이, 머리 쪽으로 갈수록 적게 나누고 머리도 조금 함께 돕니다
		if (!FMath::IsNearlyZero(Yaw) && Pose.IsValidIndex(Head))
		{
			const FVector NeckDirection = (Pose[Head].GetLocation() - Pose[Chain[0]].GetLocation()).GetSafeNormal();
			FVector Axis = FVector::CrossProduct(NeckDirection, FVector::XAxisVector).GetSafeNormal();
			if (Axis.IsNearlyZero()) Axis = FVector::ZAxisVector;
			float SideSum = 0.5f;
			for (int32 Index = 0; Index < NeckCount; ++Index) SideSum += NeckCount - Index;
			for (int32 Index = 0; Index < Chain.Num(); ++Index)
			{
				const float Share = (Index >= NeckCount ? 0.5f : NeckCount - Index) / SideSum;
				// 이 축으로 양수 회전하면 머리가 +X(사슴 왼쪽)로 가므로, 오른쪽이 양수인 Yaw는 반대로 줍니다
				TurnPoseBone(Skeleton, Pose, Chain[Index], FQuat(Axis, -FMath::DegreesToRadians(Yaw * Share)));
			}
		}
	};
	// 머리가 가슴보다 MinHeadForward 이상 앞에 있어야 목이 보입니다. 모자라면 목을 덜 젖힙니다(몸으로 파고들지 않게)
	const int32 Chest = Skeleton.GetParentIndex(Chain[0]);
	auto HeadForward = [&]() { return Pose.IsValidIndex(Chest) && Pose.IsValidIndex(Head) ? Pose[Head].GetLocation().Y - Pose[Chest].GetLocation().Y : MinHeadForward; };
	ApplyNeck(1.0f);
	if (HeadForward() < MinHeadForward && Pitch > 0.0f)
	{
		// 목을 덜 젖히다가 그래도 모자라면 조금 앞으로 숙여서라도 머리를 가슴 앞에 둡니다
		float Low = -0.5f, High = 1.0f;
		for (int32 Step = 0; Step < 6; ++Step)
		{
			const float Mid = (Low + High) * 0.5f;
			ApplyNeck(Mid);
			(HeadForward() >= MinHeadForward ? Low : High) = Mid;
		}
		ApplyNeck(Low);
	}
}

FVector AShotFearMonster::GetExecuteLookTarget() const
{
	// 사슴 얼굴 대신 뿔이 내 몸에 박힌 곳(가슴)을 내려다봅니다. 몸이 뿔을 따라 움직이니 시선도 함께 휘둘립니다
	if (const APawn* Victim = ExecuteVictim)
	{
		return GetAntlerHoldLocation() + Victim->GetActorForwardVector() * 20.0f - FVector(0.0f, 0.0f, 10.0f);
	}
	return GetMesh() ? GetMesh()->GetSocketLocation(HeadBone) : GetActorLocation();
}

bool AShotFearMonster::ShouldBlackOutVictim(const FVector& Eyes) const
{
	// 바닥에 떨어지는 순간에만 까맣게 합니다. 놓여나면 기절한 시점으로 돌아옵니다
	return GetExecuteTime() >= GetLandTime() - 0.05f;
}

float AShotFearMonster::GetVictimHangAlpha() const
{
	const float Time = GetExecuteTime();
	if (Time < 0.0f)
	{
		return 0.0f;
	}
	// 찔린 순간부터 축 늘어진 자세로 바뀝니다
	return FMath::SmoothStep(GoreTime, GoreTime + CarryBlendTime, Time) * (1.0f - FMath::SmoothStep(GetLandTime() - 0.05f, GetLandTime() + 0.1f, Time));
}

void AShotFearMonster::OnExecutionGrab(ADimhallowCharacter* Victim)
{
	// 처형 동안에는 각 컴퓨터가 같은 시간표로 플레이어를 직접 놓습니다. 서버 위치를 받거나 바로잡으면 뿔에서 떨려 보입니다
	Victim->SetReplicateMovement(false);
	Victim->GetCharacterMovement()->bIgnoreClientMovementErrorChecksAndCorrection = true;

	// 이번 처형의 흔들기 무작위 값을 정합니다. 잡힌 플레이어와 같이 복제되어 모든 컴퓨터가 똑같이 흔듭니다
	ShakeSeed = FMath::Rand();
}

void AShotFearMonster::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AShotFearMonster, ShakeSeed);
	DOREPLIFETIME(AShotFearMonster, StutterSeed);
	DOREPLIFETIME(AShotFearMonster, RearCount);
	DOREPLIFETIME(AShotFearMonster, RearCancelCount);
}

void AShotFearMonster::OnExecutionRelease(ADimhallowCharacter* Victim)
{
	Victim->SetReplicateMovement(true);
	Victim->GetCharacterMovement()->bIgnoreClientMovementErrorChecksAndCorrection = false;
	Victim->ForceNetUpdate();
}

float AShotFearMonster::GetExecuteFreezeTime() const
{
	return GoreHoldTime;
}

void AShotFearMonster::GetShakeStops(TArray<FShakeStop, TInlineAllocator<12>>& OutStops) const
{
	// 가운데에서 첫 끝까지 반 번, 그 뒤로 끝에서 끝까지 ShakeCount번 넘어갑니다. 마지막은 늘 던지는 반대쪽(왼쪽) 끝에서 끝나서,
	// 던질 때 그 끝에서 반대쪽으로 크게 휘둘러 던집니다.
	// 매번 좌우 각도·걸리는 시간·위아래 기울기를 정해진 범위 안에서 무작위로 바꿔 너무 규칙적이지 않게 합니다.
	// 서버가 정한 ShakeSeed로 뽑아서 모든 컴퓨터에서 똑같이 흔듭니다
	FRandomStream Random(ShakeSeed);
	const int32 Swings = FMath::Clamp(ShakeCount, 1, 10);
	const float FirstSide = (Swings % 2 == 0) ? -1.0f : 1.0f;
	OutStops.Reset();
	for (int32 Index = 0; Index <= Swings; ++Index)
	{
		FShakeStop Stop;
		const float Side = (Index % 2 == 0) ? FirstSide : -FirstSide;
		Stop.Yaw = Side * ShakeAngle * (1.0f + ShakeAngleJitter * Random.FRandRange(-1.0f, 1.0f));
		Stop.Pitch = ShakeNodAngle * Random.FRandRange(-1.0f, 1.0f);
		// 한 번 넘어가는 시간 중 휘두르는 부분과 끝에서 멈추는 부분(ShakeHold)을 따로 무작위로 늘이고 줄입니다
		const float Slot = GetSwingTime() * (Index == 0 ? 0.5f : 1.0f);
		const float Hold = FMath::Clamp(ShakeHold, 0.0f, 0.8f);
		Stop.MoveTime = Slot * (1.0f - Hold) * (1.0f + ShakeSpeedJitter * Random.FRandRange(-1.0f, 1.0f));
		Stop.HoldTime = Slot * Hold * (1.0f + ShakeHoldJitter * Random.FRandRange(-1.0f, 1.0f));
		OutStops.Add(Stop);
	}
}

float AShotFearMonster::GetShakeTime() const
{
	TArray<FShakeStop, TInlineAllocator<12>> Stops;
	GetShakeStops(Stops);
	float Total = 0.0f;
	for (const FShakeStop& Stop : Stops)
	{
		Total += Stop.MoveTime + Stop.HoldTime;
	}
	return Total;
}

void AShotFearMonster::GetShakeTurn(float Time, float& OutPitch, float& OutYaw) const
{
	OutPitch = 0.0f;
	OutYaw = 0.0f;
	float Elapsed = Time - GetShakeStartTime();
	if (Elapsed <= 0.0f)
	{
		return;
	}

	// 한 번 넘어가는 동안 tanh 곡선을 따라갑니다. 가운데는 확 빠르게 지나가고, 끝에 가까워질수록 서서히 감속해 멈춥니다.
	// 날카로울수록 가운데가 빠르고 감속이 끝에 몰립니다
	const float Steep = FMath::Lerp(1.0f, 6.0f, FMath::Clamp(ShakeSharpness, 0.0f, 1.0f));
	// 출발할 때는 천천히 움직이다가 점점 빨라지게 시간을 휘어 둡니다(ShakeWindUp)
	const float WindUp = FMath::Max(ShakeWindUp, 1.0f);
	auto Ease = [Steep, WindUp](float Alpha)
	{
		Alpha = FMath::Pow(FMath::Clamp(Alpha, 0.0f, 1.0f), WindUp);
		return 0.5f + 0.5f * FMath::Tanh(Steep * (Alpha - 0.5f)) / FMath::Tanh(Steep * 0.5f);
	};

	// 좌우와 위아래가 같은 곡선으로 함께 움직여서 대각선으로 휘두릅니다
	TArray<FShakeStop, TInlineAllocator<12>> Stops;
	GetShakeStops(Stops);
	float FromPitch = 0.0f, FromYaw = 0.0f;
	for (const FShakeStop& Stop : Stops)
	{
		// 휘두른 뒤 끝에서 HoldTime만큼 멈춰 있다가 다음으로 넘어갑니다
		if (Elapsed < Stop.MoveTime + Stop.HoldTime)
		{
			const float Alpha = Ease(Elapsed / FMath::Max(Stop.MoveTime, KINDA_SMALL_NUMBER));
			OutPitch = FMath::Lerp(FromPitch, Stop.Pitch, Alpha);
			OutYaw = FMath::Lerp(FromYaw, Stop.Yaw, Alpha);
			return;
		}
		Elapsed -= Stop.MoveTime + Stop.HoldTime;
		FromPitch = Stop.Pitch;
		FromYaw = Stop.Yaw;
	}
	// 다 흔든 뒤에는 마지막 끝에 머물다가 던집니다
	OutPitch = FromPitch;
	OutYaw = FromYaw;
}

void AShotFearMonster::GetNeckTurn(float Time, float& OutPitch, float& OutYaw) const
{
	// 찌르기(더 숙임) → 들기(위로 젖힘) → 흔들기(좌우) → 던지기(오른쪽으로 휘두름) → 제자리.
	// 몸은 +Y를 보고 +X가 왼쪽이라 X축으로 돌리면 고개가 위아래로, Z축으로 돌리면 좌우로 움직입니다
	const float Lift = FMath::SmoothStep(GoreTime, GetShakeStartTime(), Time) * (1.0f - FMath::SmoothStep(GetReleaseTime(), GetLandTime(), Time));
	const float Dip = FMath::SmoothStep(0.0f, GoreTime * 0.8f, Time) * (1.0f - FMath::SmoothStep(GoreTime, GoreTime + LiftTime * 0.6f, Time));
	const float TossStart = GetShakeStartTime() + GetShakeTime();
	const float Toss = FMath::SmoothStep(TossStart, TossStart + TossTime, Time);
	const float Settle = 1.0f - FMath::SmoothStep(GetLandTime(), GetLandTime() + LandHoldTime, Time);
	float ShakePitch = 0.0f, ShakeYaw = 0.0f;
	GetShakeTurn(Time, ShakePitch, ShakeYaw);
	// 흔들 때의 위아래 기울기는 던지면서 풀립니다
	OutPitch = LiftAngle * Lift - GoreDipAngle * Dip + ShakePitch * (1.0f - Toss);
	// Z축 양수 회전은 +Y(앞)를 -X(사슴의 오른쪽)로 돌립니다. 흔들기가 왼쪽 끝에서 끝나면 거기서 오른쪽으로 크게 휘둘러 던집니다
	OutYaw = FMath::Lerp(ShakeYaw, TossAngle, Toss) * Settle;
}

bool AShotFearMonster::LocksVictimView() const
{
	const float Time = GetExecuteTime();
	return Time >= GoreTime && Time < GetReleaseTime();
}

FQuat AShotFearMonster::GetVictimViewAnchor() const
{
	// 뿔 위에 걸친 뒤에는 늦게 따라오는 머리 회전을 써서, 1인칭 시야 각도만 뒤늦게 끌려갑니다
	if (bVictimInHeadTaken && IsVictimViewSettled())
	{
		return LaggedHead;
	}
	return GetMesh() ? GetMesh()->GetSocketQuaternion(HeadBone) : GetActorQuat();
}

FVector AShotFearMonster::GetVictimViewCentre() const
{
	return GetMesh() ? GetMesh()->GetSocketLocation(HeadBone) : GetActorLocation();
}

float AShotFearMonster::GetVictimHurtFlash() const
{
	const float Time = GetExecuteTime();
	if (Time < 0.0f || Time >= GetLandTime())
	{
		return 0.0f;
	}
	// 뿔이 들어가는 순간 크게, 흔들 때마다 약하게 번쩍입니다
	const float Gore = FMath::SmoothStep(GoreTime * 0.6f, GoreTime, Time) * (1.0f - FMath::SmoothStep(GoreTime, GoreTime + 0.5f, Time));
	float ShakePitch = 0.0f, ShakeYaw = 0.0f;
	GetShakeTurn(Time, ShakePitch, ShakeYaw);
	const float Shake = Time < GetShakeStartTime() + GetShakeTime() ? FMath::Clamp(FMath::Abs(ShakeYaw) / FMath::Max(ShakeAngle, 1.0f), 0.0f, 1.0f) * 0.3f : 0.0f;
	return GoreFlash * FMath::Max(Gore, Shake);
}

float AShotFearMonster::GetExecuteViewRoll() const
{
	// 사슴 목(목 뿌리 → 머리)이 플레이어 기준 좌우로 실제로 기운 각도입니다. 양수 롤은 화면 위쪽이 오른쪽으로 기웁니다
	const APawn* Victim = ExecuteVictim;
	const USkeletalMeshComponent* Body = GetMesh();
	if (!LocksVictimView() || !Victim || !Body || HuntNeckBones.Num() == 0)
	{
		return 0.0f;
	}
	FVector Neck = Body->GetSocketLocation(HeadBone) - Body->GetSocketLocation(HuntNeckBones[0]);
	const FVector Forward = Victim->GetActorForwardVector().GetSafeNormal2D();
	const FVector Right = Victim->GetActorRightVector().GetSafeNormal2D();
	Neck -= Forward * FVector::DotProduct(Neck, Forward);
	// 목이 시선 방향으로 거의 누워 있으면 좌우 기울기를 정할 수 없고, 아래를 향하면 각도가 180° 튀므로 위아래 크기만 쓰고 범위를 제한합니다
	if (Neck.Size() < 5.0f)
	{
		return 0.0f;
	}
	const float Lean = FMath::RadiansToDegrees(FMath::Atan2(FVector::DotProduct(Neck, Right), FMath::Abs(Neck.Z)));
	return FMath::Clamp(Lean, -75.0f, 75.0f);
}

bool AShotFearMonster::IsVictimViewSettled() const
{
	const float Time = GetExecuteTime();
	return Time >= GoreTime + CarryBlendTime && Time < GetReleaseTime();
}
