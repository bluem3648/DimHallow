// Copyright Epic Games, Inc. All Rights Reserved.

#include "Monster/WellGhost.h"
#include "Camera/PlayerCameraManager.h"
#include "AnimationRuntime.h"
#include "Components/AudioComponent.h"
#include "Components/LocalLightComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Animation/AnimSequenceBase.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "Camera/CameraComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Monster/WellGhostAnimInstance.h"
#include "Components/StaticMeshComponent.h"
#include "Dimhallow.h"
#include "DimhallowCharacter.h"
#include "EngineUtils.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "Interaction/WellWinchActor.h"
#include "Items/FlashlightItem.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Monster/SoundSourceSubsystem.h"
#include "Multiplayer/PlayerOptions.h"
#include "Net/UnrealNetwork.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"
#include "UObject/UObjectIterator.h"

AWellGhost::AWellGhost()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	bAlwaysRelevant = true;
	SetNetUpdateFrequency(30.0f);

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	// 귀신 몸: 얼굴이 액터 원점에 오도록 내리고(잡힌 사람 시선이 원점을 봅니다), 모델이 +Y를 보므로 앞(+X)으로 돌립니다
	static ConstructorHelpers::FObjectFinder<USkeletalMesh> GhostMesh(TEXT("/Game/Monster/WellGhost/SK_WellGhost.SK_WellGhost"));
	Mesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(Root);
	Mesh->SetSkeletalMeshAsset(GhostMesh.Object);
	Mesh->SetRelativeLocationAndRotation(FVector(0.0f, 0.0f, -150.0f), FRotator(0.0f, -90.0f, 0.0f));
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCanEverAffectNavigation(false);
	// 한 번에 동작 하나를 틀되, 잡았을 때 그 위에 고개를 옆으로 꺾을 수 있는 애니메이션 인스턴스를 씁니다
	Mesh->SetAnimationMode(EAnimationMode::AnimationBlueprint);
	Mesh->AnimClass = UWellGhostAnimInstance::StaticClass();
	// 손 위치로 잡힌 사람을 옮기므로 화면에 안 보여도 포즈를 계산합니다
	Mesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;

	WellLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("WellLight"));
	WellLight->SetupAttachment(Root);
	WellLight->SetUsingAbsoluteLocation(true);
	WellLight->SetIntensityUnits(ELightUnits::Candelas);
	WellLight->SetIntensity(60.0f);
	WellLight->SetAttenuationRadius(900.0f);
	WellLight->SetLightColor(FLinearColor(1.0f, 0.04f, 0.02f));
	WellLight->SetCastShadows(false);

	FaceLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("FaceLight"));
	FaceLight->SetupAttachment(Root);
	FaceLight->SetUsingAbsoluteLocation(true);
	FaceLight->SetIntensityUnits(ELightUnits::Candelas);
	FaceLight->SetLightColor(FaceLightColor);
	FaceLight->SetCastShadows(false);
	FaceLight->SetVisibility(false);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> BlobShape(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> BlackWater(TEXT("/Game/Monster/WellGhost/M_WellGhost_BlackWater.M_WellGhost_BlackWater"));
	VomitMesh = BlobShape.Object;
	VomitMaterial = BlackWater.Object;
	// 검은 물 덩어리는 월드 자리로 직접 옮기고, 화면 방울은 잡힌 사람 카메라에 붙여 카메라 기준 자리로 둡니다
	VomitBlobs = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("VomitBlobs"));
	VomitBlobs->SetupAttachment(Root);
	VomitBlobs->SetUsingAbsoluteLocation(true);
	VomitBlobs->SetUsingAbsoluteRotation(true);
	VomitBlobs->SetUsingAbsoluteScale(true);
	ScreenDrops = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("ScreenDrops"));
	ScreenDrops->SetupAttachment(Root);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Card(TEXT("/Engine/BasicShapes/Plane.Plane"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> ScreenBlood(TEXT("/Game/Monster/WellGhost/M_WellGhost_ScreenBlood.M_WellGhost_ScreenBlood"));
	ScreenBloodMesh = Card.Object;
	ScreenBloodMaterial = ScreenBlood.Object;
	for (UInstancedStaticMeshComponent* Blob : { VomitBlobs.Get(), ScreenDrops.Get() })
	{
		Blob->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Blob->SetCanEverAffectNavigation(false);
		Blob->SetCastShadow(false);
	}
	VomitBlobs->SetStaticMesh(VomitMesh);
	if (VomitMaterial) VomitBlobs->SetMaterial(0, VomitMaterial);
	ScreenDrops->SetStaticMesh(ScreenBloodMesh);
	if (ScreenBloodMaterial) ScreenDrops->SetMaterial(0, ScreenBloodMaterial);
	// 각 카드가 아틀라스 네 칸 중 어느 칸인지(U·V 오프셋)
	ScreenDrops->NumCustomDataFloats = 2;

	HangVignette = CreateDefaultSubobject<UPostProcessComponent>(TEXT("HangVignette"));
	HangVignette->SetupAttachment(Root);
	HangVignette->bUnbound = true;
	HangVignette->bEnabled = false;
	HangVignette->Priority = 10.0f;
	HangVignette->Settings.bOverride_VignetteIntensity = true;

	BlackoutView = CreateDefaultSubobject<UPostProcessComponent>(TEXT("BlackoutView"));
	BlackoutView->SetupAttachment(Root);
	BlackoutView->bUnbound = true;
	BlackoutView->bEnabled = false;
	BlackoutView->Priority = 11.0f;
	BlackoutView->Settings.bOverride_AutoExposureBias = true;

	for (const TCHAR* Name : { TEXT("EyeGlintLeft"), TEXT("EyeGlintRight") })
	{
		UStaticMeshComponent* Glint = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Glint->SetupAttachment(Mesh, TEXT("Head"));
		Glint->SetStaticMesh(VomitMesh);
		Glint->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Glint->SetCanEverAffectNavigation(false);
		Glint->SetCastShadow(false);
		Glint->SetHiddenInGame(true);
		EyeGlints.Add(Glint);
	}

	// 소리 재생기: 깜빡임 지직, 추격 음악 두 겹(부드러운 심장·쿵쾅 심장, 함께 돌며 거리로 섞음), 매달린 사람 주변 울림
	auto MakeAudio = [this](const TCHAR* Name, bool bSpatial)
	{
		UAudioComponent* Audio = CreateDefaultSubobject<UAudioComponent>(Name);
		Audio->SetupAttachment(Root);
		Audio->SetUsingAbsoluteLocation(true);
		Audio->bAutoActivate = false;
		Audio->bAllowSpatialization = bSpatial;
		return Audio;
	};
	FlickerAudio = MakeAudio(TEXT("FlickerAudio"), true);
	ChaseSoftAudio = MakeAudio(TEXT("ChaseSoftAudio"), false);
	ChaseHeavyAudio = MakeAudio(TEXT("ChaseHeavyAudio"), false);
	HangEchoAudio = MakeAudio(TEXT("HangEchoAudio"), true);

	// 우물 귀신 소리는 /Game/Audio/Monster/WellGhost 에 모아 두었습니다
	auto LoadSound = [](const TCHAR* Name) -> USoundBase*
	{
		return LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("/Game/Audio/Monster/WellGhost/%s.%s"), Name, Name));
	};
	LaughSound = LoadSound(TEXT("WG_Cry"));
	ChokeSound = LoadSound(TEXT("WG_Choke"));
	JumpscareSound = LoadSound(TEXT("WG_Scream"));
	FlickerSound = LoadSound(TEXT("WG_Flicker_Loop"));
	EmergeSound = LoadSound(TEXT("WG_Emerge"));
	ChaseSoftSound = LoadSound(TEXT("WG_ChaseSoft_Loop"));
	ChaseHeavySound = LoadSound(TEXT("WG_ChaseHeavy_Loop"));
	StareSound = LoadSound(TEXT("WG_Stare"));
	VomitSound = LoadSound(TEXT("WG_Vomit"));
	DiveSound = LoadSound(TEXT("WG_Dive"));
	HangChokeSound = LoadSound(TEXT("WG_HangChoke"));
	HangEchoSound = LoadSound(TEXT("WG_HangEcho_Loop"));
	HangCreakSound = LoadSound(TEXT("WG_WoodCreak"));
	RescueSound = LoadSound(TEXT("WG_Rescue"));
	ReturnBreathSound = LoadSound(TEXT("WG_ReturnBreath"));
	ReturnBubbleSound = LoadSound(TEXT("WG_ReturnBubbles"));
	// 손전등을 직접 켜고 끌 때와 같은 딸깍 소리입니다
	static ConstructorHelpers::FObjectFinder<USoundBase> Click(TEXT("/Game/Audio/Interaction/Flashlight_On.Flashlight_On"));
	FlashlightClickSound = Click.Object;
	static ConstructorHelpers::FObjectFinder<UAnimSequenceBase> Struggle(TEXT("/Game/Characters/Player/Anims/A_Player_HangStruggle.A_Player_HangStruggle"));
	StruggleAnimation = Struggle.Object;
	static ConstructorHelpers::FObjectFinder<UAnimSequenceBase> HeldStruggle(TEXT("/Game/Characters/Player/Anims/A_Player_GrabStruggle.A_Player_GrabStruggle"));
	HeldStruggleAnimation = HeldStruggle.Object;
	static ConstructorHelpers::FObjectFinder<UAnimSequenceBase> AppearAnim(TEXT("/Game/Monster/WellGhost/A_WellGhost_Appear.A_WellGhost_Appear"));
	static ConstructorHelpers::FObjectFinder<UAnimSequenceBase> ChaseAnim(TEXT("/Game/Monster/WellGhost/A_WellGhost_Chase.A_WellGhost_Chase"));
	static ConstructorHelpers::FObjectFinder<UAnimSequenceBase> GrabAnim(TEXT("/Game/Monster/WellGhost/A_WellGhost_Grab.A_WellGhost_Grab"));
	AppearAnimation = AppearAnim.Object;
	static ConstructorHelpers::FObjectFinder<UAnimSequenceBase> RiseAnim(TEXT("/Game/Monster/WellGhost/A_WellGhost_Rise.A_WellGhost_Rise"));
	static ConstructorHelpers::FObjectFinder<UAnimSequenceBase> IdleAnim(TEXT("/Game/Monster/WellGhost/A_WellGhost_Idle.A_WellGhost_Idle"));
	RiseAnimation = RiseAnim.Object;
	IdleAnimation = IdleAnim.Object;
	ChaseAnimation = ChaseAnim.Object;
	GrabAnimation = GrabAnim.Object;
}

void AWellGhost::InitWell(AWellWinchActor* InWinch, const FVector& InWellOrigin)
{
	Winch = InWinch;
	WellOrigin = InWellOrigin;
}

void AWellGhost::BeginPlay()
{
	Super::BeginPlay();

	BodyOffset = Mesh->GetRelativeTransform();
	// 눈빛은 모델 기본 자세의 눈 자리를 머리 뼈 기준으로 바꿔 붙입니다(모델은 +Y를 봅니다)
	if (const USkeletalMesh* Asset = Mesh->GetSkeletalMeshAsset())
	{
		const int32 Head = Asset->GetRefSkeleton().FindBoneIndex(TEXT("Head"));
		if (Head != INDEX_NONE) HeadRestPose = FAnimationRuntime::GetComponentSpaceTransformRefPose(Asset->GetRefSkeleton(), Head);
	}

	// 빨간 불은 우물 속에 둡니다
	WellLight->SetWorldLocation(FVector(WellOrigin) + FVector(0.0f, 0.0f, -150.0f));

	// 갑자기 나타나 빠르게 덮치므로 텍스처를 그때 불러오면 얼굴이 흐릿하고 각져 보입니다. 불이 깜빡이는 동안 미리 다 불러옵니다
	if (GetNetMode() != NM_DedicatedServer)
		for (UMeshComponent* Part : { static_cast<UMeshComponent*>(Mesh.Get()), static_cast<UMeshComponent*>(VomitBlobs.Get()), static_cast<UMeshComponent*>(ScreenDrops.Get()) })
			if (Part) Part->PrestreamTextures(TexturePreloadTime, true);

	if (HasAuthority())
	{
		RevealStartTime = GetServerTime();
		PhaseStartTime = GetWorld()->GetTimeSeconds();
		MoveGhostTo(GetEmergeLocation(0.0f), FRotator(0.0f, GetActorRotation().Yaw, 0.0f));
		UE_LOG(LogDimhallow, Log, TEXT("[WellGhost] %s reveal starts"), *GetName());
	}
	OnRep_Phase();
}

void AWellGhost::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	RestoreLights();
	RestoreSound();
	RestoreChaseLights();
	ClearVictimScreen();
	ClearScreenDrops();
	StopVictimStruggle();
	// 어떤 이유로든 사라지면 잡고 있던 사람을 놓아줍니다
	if (HasAuthority() && IsValid(Victim) && Victim->GetCaptor() == this) Victim->EndExecutionOnServer();
	Super::EndPlay(EndPlayReason);
}

void AWellGhost::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AWellGhost, Phase);
	DOREPLIFETIME(AWellGhost, RevealStartTime);
	DOREPLIFETIME(AWellGhost, ServerLocation);
	DOREPLIFETIME(AWellGhost, ServerRotation);
	DOREPLIFETIME(AWellGhost, Victim);
	DOREPLIFETIME(AWellGhost, bStaring);
	DOREPLIFETIME(AWellGhost, HangStartTime);
	DOREPLIFETIME(AWellGhost, Winch);
	DOREPLIFETIME(AWellGhost, WellOrigin);
}

void AWellGhost::OnRep_Phase()
{
	// 드러나기 전에는 몸도 빨간 불도 보이지 않습니다. 깜빡임 끝무렵 우물 속에서 솟아오르는 몸만 먼저 보이고, 빨간 불은 다 올라온 뒤 암전이 끝날 때 켜집니다
	SetActorHiddenInGame((Phase == EWellGhostPhase::Reveal && !bEmerging) || Phase == EWellGhostPhase::Hang);
	WellLight->SetVisibility(Phase != EWellGhostPhase::Reveal);
	if (Phase != EWellGhostPhase::Reveal) RestoreLights();
	if (Phase == EWellGhostPhase::Grab)
	{
		GrabLocalStart = GetWorld()->GetTimeSeconds();
		bScreamed = false;
	}
	UpdateGhostAnimation();
	PlayPhaseSounds();
}

float AWellGhost::GetRiseTime() const
{
	return RiseAnimation ? RiseAnimation->GetPlayLength() / FMath::Max(RisePlayRate, 0.1f) : 0.0f;
}

void AWellGhost::UpdateGhostAnimation()
{
	// 암전이 되면 어둠 속에서 접힌 허리를 펴고 고개를 들어, 빨간 불이 켜질 때는 가만히 떠 있다가, 추격은 달려드는 동작, 잡은 뒤로는 잡은 자세 그대로 다이빙합니다. 복귀는 접힌 자세
	UAnimSequenceBase* Wanted = AppearAnimation;
	bool bLoop = true;
	float Rate = 1.0f;
	if (Phase == EWellGhostPhase::Reveal || Phase == EWellGhostPhase::Appear)
	{
		const float Since = GetBlackoutTime();
		if (Since >= AppearDuration + GetRiseTime() && IdleAnimation) Wanted = IdleAnimation;
		else if (Since >= AppearDuration && RiseAnimation) { Wanted = RiseAnimation; bLoop = false; Rate = FMath::Max(RisePlayRate, 0.1f); }
	}
	else if (Phase == EWellGhostPhase::Hunt) Wanted = bStaring && IdleAnimation ? IdleAnimation : ChaseAnimation;
	else if (Phase == EWellGhostPhase::Grab || Phase == EWellGhostPhase::Dive || Phase == EWellGhostPhase::Hang) Wanted = GrabAnimation;
	if (!Wanted || !Mesh) return;
	// 고개 꺾기 인스턴스를 유지해야 하므로 Mesh->PlayAnimation(인스턴스를 새로 만듦) 대신 인스턴스에 직접 겁니다
	UAnimSingleNodeInstance* Single = Mesh->GetSingleNodeInstance();
	if (!Single) return;
	if (Wanted == PlayingAnimation && Single->GetAnimationAsset() == Wanted) return;
	PlayingAnimation = Wanted;
	Single->SetAnimationAsset(Wanted, bLoop, Rate);
	Single->SetPlaying(true);
}

float AWellGhost::GetServerTime() const
{
	const AGameStateBase* State = GetWorld()->GetGameState();
	return State ? State->GetServerWorldTimeSeconds() : GetWorld()->GetTimeSeconds();
}

FVector AWellGhost::GetNeckLocation() const
{
	static const FName NeckBone(TEXT("neck"));
	if (Mesh && Mesh->GetBoneIndex(NeckBone) != INDEX_NONE) return Mesh->GetBoneLocation(NeckBone);
	return GetActorTransform().TransformPosition(FVector(0.0f, 0.0f, -13.0f));
}

FRotator AWellGhost::GetVictimView(const FVector& Eyes) const
{
	// 매달린 뒤에는 우물 입구(숨은 귀신 자리)를 올려다봅니다
	if (Phase == EWellGhostPhase::Hang) return (GetActorLocation() - Eyes).Rotation();
	// 우물에 들어가면 바닥을 내려다봅니다. 바닥이 점점 다가옵니다
	if (Phase == EWellGhostPhase::Dive && Eyes.Z < WellOrigin.Z - LookDownDepth)
		return FRotationMatrix::MakeFromXZ(FVector(0.0f, 0.0f, -1.0f), GetActorForwardVector()).Rotator();
	// 귀신 얼굴 한가운데를 봅니다. 화면 위쪽은 고개를 꺾지 않았을 때의 정수리 쪽이라 꺾인 고개가 그만큼만 기울어져 보입니다.
	// 몸의 위쪽을 쓰면 턱 밑에서 올려다볼 때 보는 방향과 거의 겹쳐 화면이 옆으로 눕습니다
	FVector Up = GetActorUpVector();
	static const FName HeadBone(TEXT("Head")), HeadTop(TEXT("head_end")), HeadFront(TEXT("headfront"));
	if (Mesh && Mesh->GetBoneIndex(HeadFront) != INDEX_NONE && Mesh->GetBoneIndex(HeadTop) != INDEX_NONE)
	{
		const FVector Head = Mesh->GetBoneLocation(HeadBone);
		const FVector Forward = (Mesh->GetBoneLocation(HeadFront) - Head).GetSafeNormal();
		const FVector FaceUp = FVector::VectorPlaneProject(Mesh->GetBoneLocation(HeadTop) - Head, Forward).GetSafeNormal();
		if (!Forward.IsNearlyZero() && !FaceUp.IsNearlyZero()) Up = FQuat(Forward, FMath::DegreesToRadians(-HeadRollNow)).RotateVector(FaceUp);
	}
	return FRotationMatrix::MakeFromXZ(GetFacePoint(ViewAimAboveMouth) - Eyes, Up).Rotator();
}

USkeletalMeshComponent* AWellGhost::GetHangedBody() const
{
	return Phase == EWellGhostPhase::Hang && IsValid(Victim) && Victim->GetCaptor() == this ? Victim->GetMesh() : nullptr;
}

FVector AWellGhost::GetLeashAnchor() const
{
	return Winch ? Winch->GetHangingRopeTopWorld() : FVector(WellOrigin) + FVector(0.0f, 0.0f, 310.0f);
}

void AWellGhost::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// 추격 판정(목줄 길이 등)은 보여 주는 자리가 아니라 진짜 자리로 합니다
	ReleaseBody();
	if (Phase == EWellGhostPhase::Reveal) TickReveal();

	if (HasAuthority())
	{
		TickServer(DeltaSeconds);
	}
	else
	{
		// 다른 컴퓨터는 서버 위치로 부드럽게 따라갑니다
		const FVector Location = FMath::VInterpTo(GetActorLocation(), ServerLocation, DeltaSeconds, 12.0f);
		const FRotator Rotation = FMath::RInterpTo(GetActorRotation(), ServerRotation, DeltaSeconds, 10.0f);
		SetActorLocationAndRotation(Location, Rotation);
	}

	if (!bStaring) StareLocalStart = -1.0f;
	else if (StareLocalStart < 0.0f) StareLocalStart = GetWorld()->GetTimeSeconds();
	if (Phase <= EWellGhostPhase::Hunt) UpdateGhostAnimation();
	TickBlackout(DeltaSeconds);
	TickBlink(DeltaSeconds);
	TickVictim();
	TickVictimView(DeltaSeconds);
	TickFaceLight();
	TickChaseFlicker();
	TickFace(DeltaSeconds);
	TickVomit(DeltaSeconds);
	TickSounds(DeltaSeconds);
}

bool AWellGhost::DrivesVictimView(const FVector& Eyes) const
{
	return Phase == EWellGhostPhase::Grab || (Phase == EWellGhostPhase::Dive && Eyes.Z >= WellOrigin.Z - LookDownDepth);
}

void AWellGhost::TickVictimView(float DeltaSeconds)
{
	const UCameraComponent* Camera = IsValid(Victim) && Victim->GetCaptor() == this ? Victim->GetFirstPersonCameraComponent() : nullptr;
	const FVector Eyes = Camera ? Camera->GetComponentLocation() : FVector::ZeroVector;
	if (!Camera || !DrivesVictimView(Eyes))
	{
		bVictimViewTaken = false;
		return;
	}
	// 시선을 귀신 몸 기준으로 기억해 귀신이 홱 돌면 화면도 그만큼 바로 돕니다. 뒤늦게 따라가면 날아가기 시작할 때와 우물로 꺾일 때 얼굴이 화면 밖으로 밀립니다.
	// 고개가 꺾이고 튀는 움직임만 부드럽게 따라갑니다
	const FQuat Want = GetActorQuat().Inverse() * GetVictimView(Eyes).Quaternion();
	// 잡힌 직후 몇 프레임은 몸이 붙들린 자세로 옮겨 가는 중이라 바로 맞춥니다. 부드럽게 따라가면 얼굴이 아래에서 미끄러져 올라옵니다
	VictimViewInGhost = bVictimViewTaken && GetHoldTime() > 0.1f ? FMath::QInterpTo(VictimViewInGhost, Want, DeltaSeconds, VictimViewFollowSpeed) : Want;
	bVictimViewTaken = true;
	Victim->SetExecutionView((GetActorQuat() * VictimViewInGhost).Rotator());
}

void AWellGhost::TickFace(float DeltaSeconds)
{
	if (GetNetMode() == NM_DedicatedServer || !Mesh || IsHidden()) return;

	// 입: 솟아오르며 비명 지르듯 크게 벌리고, 가만히 있을 땐 살짝, 쫓을 땐 벌린 채 떨고, 잡으면 얼굴 앞에서 한껏 벌립니다
	float WantMouth = 0.0f;
	const float Now = GetWorld()->GetTimeSeconds();
	switch (Phase)
	{
	case EWellGhostPhase::Reveal: WantMouth = MouthOpenReveal; break;
	case EWellGhostPhase::Appear:
		WantMouth = GetBlackoutTime() >= AppearDuration + GetRiseTime() ? MouthOpenIdle : MouthOpenReveal;
		break;
	case EWellGhostPhase::Hunt:
		// 줄에 막혀 노려볼 때는 입을 다물고 떨지도 않습니다
		WantMouth = bStaring ? 0.0f : MouthOpenChase + MouthTremble * FMath::Sin(Now * 23.0f) * FMath::Sin(Now * 7.3f);
		break;
	case EWellGhostPhase::Grab:
	case EWellGhostPhase::Dive:
	case EWellGhostPhase::Hang:
		// 잡은 직후에는 입을 다문 무표정으로 쳐다보다가, 비명 때 입이 갑자기 찢어지듯 벌어집니다
		WantMouth = Phase != EWellGhostPhase::Hang && GetHoldTime() < GetScreamTime() ? 0.0f : MouthOpenGrab;
		break;
	default: break;
	}
	const bool bHolding = Phase == EWellGhostPhase::Grab || Phase == EWellGhostPhase::Dive || Phase == EWellGhostPhase::Hang;
	MouthWeight = FMath::FInterpTo(MouthWeight, FMath::Clamp(WantMouth, 0.0f, 1.0f), DeltaSeconds, bHolding && WantMouth > MouthWeight ? MouthSnapSpeed : MouthSpeed);
	Mesh->SetMorphTarget(TEXT("MouthOpen"), MouthWeight);

	// 비명: 각 컴퓨터에서 입이 열리는 순간 한 번
	if (!bScreamed && GetHoldTime() >= GetScreamTime())
	{
		bScreamed = true;
		ScreamLocalStart = Now;
		PlayGhostSound(JumpscareSound, GetActorLocation());
	}

	// 잡은 직후에는 눈동자가 바늘구멍만큼 줄고 빛도 꺼져 새까만 눈이다가, 비명과 함께 입이 찢어질 때 빨갛게 타오릅니다
	const bool bDarkEyes = bHolding && !bScreamed;
	EyeGlowNow = bDarkEyes ? 0.0f : FMath::FInterpTo(EyeGlowNow, bHolding ? ScreamEyeGlow : 1.0f, DeltaSeconds, bHolding ? EyeIgniteSpeed : 8.0f);
	// 암전: 처음엔 눈도 꺼져 있다가 어둠 속에서 두 눈만 켜집니다. 화면을 어둡게 한 만큼 눈빛을 올려 눈은 그대로 보입니다
	const float Dark = Phase == EWellGhostPhase::Reveal ? GetBlackoutTime() : -1.0f;
	if (Dark >= 0.0f) EyeGlowNow = FMath::Clamp((Dark - EyesIgniteDelay) / 0.08f, 0.0f, 1.0f);
	const float Boost = FMath::Pow(2.0f, BlackoutWeight * BlackoutStops);
	PinpointWeight = FMath::FInterpTo(PinpointWeight, bDarkEyes ? 1.0f : bHolding ? ScreamPinpoint : 0.0f, DeltaSeconds, bHolding ? EyeIgniteSpeed : 8.0f);
	static const FName IrisSlot(TEXT("M_WellGhostEye_Iris")), GlowParameter(TEXT("EmissiveColor")), ColorParameter(TEXT("DiffuseColor"));
	if (!IrisMaterial)
	{
		const int32 Slot = Mesh->GetMaterialIndex(IrisSlot);
		if (Slot != INDEX_NONE) IrisMaterial = Mesh->CreateDynamicMaterialInstance(Slot);
		if (IrisMaterial)
		{
			IrisGlowBase = IrisMaterial->K2_GetVectorParameterValue(GlowParameter);
			IrisColorBase = IrisMaterial->K2_GetVectorParameterValue(ColorParameter);
		}
		for (const FName Name : { FName(TEXT("M_WellGhost")), FName(TEXT("M_WellGhostEye_Sclera")) })
		{
			const int32 Skin = Mesh->GetMaterialIndex(Name);
			if (Skin != INDEX_NONE) SocketMaterials.Add(Mesh->CreateDynamicMaterialInstance(Skin));
		}
	}
	// 붙들고 있는 동안 눈구멍에는 얼굴 조명이 닿지 않아 푹 꺼진 구멍처럼 보입니다
	for (UMaterialInstanceDynamic* Skin : SocketMaterials)
		if (Skin) Skin->SetScalarParameterValue(TEXT("SocketDark"), bHolding ? GrabSocketDark : 0.0f);
	if (IrisMaterial)
	{
		// 꺼진 동안은 얼굴 조명에 빨갛게 비치지도 않게 색까지 까맣게 합니다
		IrisMaterial->SetVectorParameterValue(GlowParameter, IrisGlowBase * EyeGlowNow * Boost);
		IrisMaterial->SetVectorParameterValue(ColorParameter, IrisColorBase * FMath::Min(EyeGlowNow, 1.0f));
	}

	TickEyeGlints(bHolding || Phase == EWellGhostPhase::Return ? 0.0f : EyeGlowNow * Boost);

	// 피눈물이 흘러내립니다
	TearsWeight = bHolding ? FMath::Min(TearsWeight + DeltaSeconds / FMath::Max(TearsFlowTime, 0.01f), 1.0f) : FMath::FInterpTo(TearsWeight, 0.0f, DeltaSeconds, 2.0f);
	Mesh->SetMorphTarget(TEXT("EyesPinpoint"), PinpointWeight);
	Mesh->SetMorphTarget(TEXT("TearsFlow"), TearsWeight);

	// 고개: 응시가 끝나면 옆으로 천천히 거의 직각까지 꺾이며, 중간중간 프레임 단위로 홱홱 튑니다. 다이빙까지 꺾인 채로 갑니다
	if (Phase == EWellGhostPhase::Grab || Phase == EWellGhostPhase::Dive)
	{
		const float Hold = GetHoldTime();
		const float Tilt = FMath::SmoothStep(GrabStareTime, GetScreamTime(), Hold);
		const int32 Step = FMath::FloorToInt(Now * FMath::Max(HeadTwitchRate, 0.1f));
		const float Jerk = FMath::Frac(FMath::Sin(Step * 12.9898f) * 43758.5453f) * 2.0f - 1.0f;
		HeadRollNow = HeadTiltAngle * Tilt + (Hold >= GrabStareTime ? HeadTwitchAngle * Jerk : 0.0f);
	}
	else if (StareLocalStart >= 0.0f)
	{
		// 노려보기: 잠깐 똑바로 보다가 고개를 한쪽으로 뚝 꺾고, 가끔 반대쪽으로 홱 넘깁니다
		const float Stared = Now - StareLocalStart - 0.5f;
		const int32 Side = FMath::FloorToInt(Stared / FMath::Max(StareSnapInterval, 0.1f));
		const float Want = Stared < 0.0f ? 0.0f : Side % 2 == 0 ? StareTiltAngle : -StareTiltAngle;
		HeadRollNow = FMath::FInterpTo(HeadRollNow, Want, DeltaSeconds, 22.0f);
	}
	else
	{
		HeadRollNow = FMath::FInterpTo(HeadRollNow, 0.0f, DeltaSeconds, HeadRecoverSpeed);
	}
	if (UWellGhostAnimInstance* Anim = Cast<UWellGhostAnimInstance>(Mesh->GetAnimInstance())) Anim->HeadRoll = HeadRollNow;

	// 눈: 잡고 있으면 잡힌 사람을, 아니면 가장 가까운 사람을 봅니다. 머리 뼈 기준으로 좌우·위아래 각도를 재서 눈알을 굴립니다
	static const FName HeadBone(TEXT("Head")), HeadTop(TEXT("head_end")), HeadFront(TEXT("headfront"));
	FVector2D WantEyes = FVector2D::ZeroVector;
	if (Mesh->GetBoneIndex(HeadFront) != INDEX_NONE && Mesh->GetBoneIndex(HeadTop) != INDEX_NONE)
	{
		const FVector Head = Mesh->GetBoneLocation(HeadBone);
		const FVector Forward = (Mesh->GetBoneLocation(HeadFront) - Head).GetSafeNormal();
		const FVector Up = FVector::VectorPlaneProject(Mesh->GetBoneLocation(HeadTop) - Head, Forward).GetSafeNormal();
		// 고개를 꺾어도 머리 기준이 되도록 왼쪽은 어깨가 아니라 얼굴 앞·위 방향으로 구합니다(언리얼 좌표에서 앞×위 = 왼쪽)
		const FVector Left = FVector::CrossProduct(Forward, Up).GetSafeNormal();

		const ACharacter* Watched = IsValid(Victim) && Victim->GetCaptor() == this ? Victim.Get() : nullptr;
		if (!Watched)
		{
			float Best = EyeWatchRadius;
			for (TActorIterator<ADimhallowCharacter> It(GetWorld()); It; ++It)
			{
				if (It->IsDead()) continue;
				const float Distance = FVector::Dist(It->GetActorLocation(), Head);
				if (Distance < Best) { Best = Distance; Watched = *It; }
			}
		}
		if (Watched && !Forward.IsNearlyZero() && !Left.IsNearlyZero())
		{
			const FVector To = Watched->GetPawnViewLocation() - Head;
			const float Ahead = FVector::DotProduct(To, Forward);
			const float Yaw = FMath::RadiansToDegrees(FMath::Atan2(FVector::DotProduct(To, Left), FMath::Max(Ahead, 1.0f)));
			const float Pitch = FMath::RadiansToDegrees(FMath::Atan2(FVector::DotProduct(To, Up), FMath::Max(Ahead, 1.0f)));
			WantEyes = FVector2D(FMath::Clamp(Yaw / EyeMaxAngle, -1.0f, 1.0f), FMath::Clamp(Pitch / EyeMaxAngle, -1.0f, 1.0f));
		}
	}
	EyeWeight = FMath::Vector2DInterpTo(EyeWeight, WantEyes, DeltaSeconds, EyeTrackSpeed);
	Mesh->SetMorphTarget(TEXT("EyesLeft"), FMath::Max(EyeWeight.X, 0.0f));
	Mesh->SetMorphTarget(TEXT("EyesRight"), FMath::Max(-EyeWeight.X, 0.0f));
	Mesh->SetMorphTarget(TEXT("EyesUp"), FMath::Max(EyeWeight.Y, 0.0f));
	Mesh->SetMorphTarget(TEXT("EyesDown"), FMath::Max(-EyeWeight.Y, 0.0f));
}

float AWellGhost::GetHoldTime() const
{
	return Phase == EWellGhostPhase::Grab || Phase == EWellGhostPhase::Dive ? GetWorld()->GetTimeSeconds() - GrabLocalStart : -1.0f;
}

FVector AWellGhost::GetFacePoint(float ExtraUp) const
{
	static const FName HeadBone(TEXT("Head")), HeadTop(TEXT("head_end")), HeadFront(TEXT("headfront"));
	if (!Mesh || Mesh->GetBoneIndex(HeadFront) == INDEX_NONE || Mesh->GetBoneIndex(HeadTop) == INDEX_NONE) return GetActorLocation();
	// 머리 뼈에서 얼굴 앞·머리 위 방향으로 잽니다. 고개가 꺾이면 입도 같이 돕니다
	const FVector Head = Mesh->GetBoneLocation(HeadBone);
	const FVector Forward = (Mesh->GetBoneLocation(HeadFront) - Head).GetSafeNormal();
	const FVector Up = FVector::VectorPlaneProject(Mesh->GetBoneLocation(HeadTop) - Head, Forward).GetSafeNormal();
	return Head + Forward * MouthOffset.X + Up * (MouthOffset.Y + ExtraUp);
}

void AWellGhost::TickFaceLight()
{
	// 다른 괴물 처형처럼 잡힌 사람 화면에서만 켭니다. 턱 아래 앞에서 차가운 빛으로 얼굴을 밑에서 비춥니다.
	// 응시하는 동안은 겨우 보일 만큼 어둡고, 비명과 함께 지직거리다 확 밝아집니다. 우물 속으로 내려가 바닥을 보거나 화면이 꺼지면 끕니다
	const bool bHeld = Phase == EWellGhostPhase::Grab || Phase == EWellGhostPhase::Dive;
	const bool bLit = bHeld && FaceLightIntensity > 0.0f && Mesh && IsValid(Victim) && Victim->GetCaptor() == this
		&& Victim->GetFirstPersonViewer() != nullptr && !bVictimDark && !bHiddenFromVictim;
	if (FaceLight->IsVisible() != bLit) FaceLight->SetVisibility(bLit);
	if (!bLit) return;

	// 응시하는 동안은 어둑한 푸른빛, 비명부터는 푸른빛과 흰빛이 불규칙하게 번갈아 번쩍입니다
	float Intensity = FaceLightStareIntensity;
	FLinearColor Colour = FaceLightColor;
	if (GetSinceScream() >= 0.0f)
	{
		const int32 Step = FMath::FloorToInt(GetWorld()->GetTimeSeconds() * FMath::Max(FaceLightStrobeRate, 0.1f));
		const bool bFlash = FMath::Frac(FMath::Sin(Step * 78.233f) * 43758.5453f) < FaceLightFlashShare;
		Intensity = bFlash ? FaceLightFlashIntensity : FaceLightIntensity;
		Colour = bFlash ? FaceLightFlashColor : FaceLightColor;
	}
	FaceLight->SetIntensity(Intensity);
	FaceLight->SetLightColor(Colour);
	FaceLight->SetAttenuationRadius(FaceLightRadius);
	static const FName HeadBone(TEXT("Head"));
	const FVector Head = Mesh->GetBoneIndex(HeadBone) != INDEX_NONE ? Mesh->GetBoneLocation(HeadBone) : GetActorLocation();
	FaceLight->SetWorldLocation(Head + GetActorForwardVector() * FaceLightForward - GetActorUpVector() * FaceLightBelow);
}

void AWellGhost::TickVomit(float DeltaSeconds)
{
	if (GetNetMode() == NM_DedicatedServer) return;

	// 비명부터 다이빙 전까지 입에서 검은 물이 쏟아집니다. 덩어리는 중력으로 떨어지며 흐르는 쪽으로 늘어납니다
	const bool bPouring = (Phase == EWellGhostPhase::Grab || Phase == EWellGhostPhase::Dive) && GetSinceScream() >= 0.0f && GetSinceScream() < VomitPourTime
		&& !IsHidden() && VomitMesh;
	if (bPouring && !bVomitHeard)
	{
		bVomitHeard = true;
		PlayGhostSound(VomitSound, GetFacePoint());
	}
	if (bPouring)
	{
		const FVector Mouth = GetFacePoint();
		const FVector Out = GetActorForwardVector();
		BlobDebt += VomitRate * DeltaSeconds;
		while (BlobDebt >= 1.0f)
		{
			BlobDebt -= 1.0f;
			FVomitBlob& Blob = Blobs.AddDefaulted_GetRef();
			Blob.Location = Mouth + FMath::VRand() * 1.5f;
			// 앞으로 뿜지 않고 턱을 타고 아래로 쏟아집니다. 잡힌 사람 눈앞을 가리지 않게 합니다
			Blob.Velocity = (Out * 0.35f - GetActorUpVector() + FMath::VRand() * VomitSpread).GetSafeNormal() * VomitSpeed * FMath::FRandRange(0.6f, 1.15f);
			Blob.Size = VomitSize * FMath::FRandRange(0.5f, 1.3f);
		}
	}
	else
	{
		BlobDebt = 0.0f;
	}

	const float Gravity = GetWorld()->GetGravityZ();
	for (int32 Index = Blobs.Num() - 1; Index >= 0; --Index)
	{
		FVomitBlob& Blob = Blobs[Index];
		Blob.Age += DeltaSeconds;
		Blob.Velocity.Z += Gravity * DeltaSeconds;
		Blob.Location += Blob.Velocity * DeltaSeconds;
		if (Blob.Age >= VomitLife) Blobs.RemoveAtSwap(Index);
	}
	TArray<FTransform> Shapes;
	Shapes.Reserve(Blobs.Num());
	for (const FVomitBlob& Blob : Blobs)
	{
		// 기본 구는 지름 100cm. 끝무렵 작아지며 사라지고, 빠를수록 흐르는 쪽으로 늘어납니다
		const float Radius = Blob.Size * (1.0f - FMath::Square(Blob.Age / VomitLife)) / 50.0f;
		const float Stretch = 1.0f + Blob.Velocity.Size() / 200.0f;
		Shapes.Emplace(FRotationMatrix::MakeFromX(Blob.Velocity).ToQuat(), Blob.Location, FVector(Radius * Stretch, Radius, Radius));
	}
	if (VomitBlobs->GetInstanceCount() > 0) VomitBlobs->ClearInstances();
	if (Shapes.Num() > 0) VomitBlobs->AddInstances(Shapes, false, true);

	// 잡힌 사람 화면: 비명 순간 검은 방울이 튀어 붙고, 천천히 흘러내립니다. 화면이 꺼지면 떼어냅니다
	UCameraComponent* Camera = IsValid(Victim) && Victim->GetCaptor() == this && Victim->GetFirstPersonViewer() ? Victim->GetFirstPersonCameraComponent() : nullptr;
	const bool bSplashed = Camera && ScreenBloodMesh && !bVictimDark
		&& (Phase == EWellGhostPhase::Grab || Phase == EWellGhostPhase::Dive) && GetSinceScream() >= 0.0f;
	if (!bSplashed)
	{
		ClearScreenDrops();
		return;
	}
	if (ScreenDrops->GetAttachParent() != Camera)
	{
		ScreenDrops->AttachToComponent(Camera, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
		Drops.Reset();
		// 화면 가운데·아래쪽 위주로 흩뿌립니다. 시야각 90도 근처면 화면 반폭이 거리와 비슷합니다
		const float Across = ScreenDropDistance * 0.85f;
		for (int32 Index = 0; Index < ScreenDropCount; ++Index)
		{
			FScreenSplat& Splat = Drops.AddDefaulted_GetRef();
			Splat.Where = FVector2D(FMath::FRandRange(-Across, Across) * 0.8f, FMath::FRandRange(-Across * 0.5f, Across * 0.3f));
			Splat.Size = ScreenDropSize * FMath::FRandRange(0.45f, 1.0f);
			Splat.Delay = FMath::FRandRange(0.0f, ScreenDropSpread);
			Splat.Cell = Index % 4;
			Splat.bFlip = FMath::RandBool();
		}
	}

	// 카드는 기본 평면(100cm, 위가 +Z): X는 화면 오른쪽, Y는 화면 아래, 앞면은 카메라 쪽
	static const FQuat Facing = FMatrix(FVector(0.0f, 1.0f, 0.0f), FVector(0.0f, 0.0f, -1.0f), FVector(-1.0f, 0.0f, 0.0f), FVector::ZeroVector).ToQuat();
	const float SinceScream = GetSinceScream();
	if (ScreenDrops->GetInstanceCount() > 0) ScreenDrops->ClearInstances();
	for (int32 Index = 0; Index < Drops.Num(); ++Index)
	{
		const FScreenSplat& Splat = Drops[Index];
		const float Landed = SinceScream - Splat.Delay;
		if (Landed < 0.0f) continue;
		// 철썩 붙으며 살짝 퍼지고, 그 뒤로는 무게만큼 천천히 흘러내립니다
		const float Spread = FMath::Lerp(0.75f, 1.0f, FMath::Clamp(Landed / 0.06f, 0.0f, 1.0f));
		const float Down = ScreenDropSlide * Landed * (Splat.Size / FMath::Max(ScreenDropSize, 0.01f));
		const float Scale = Splat.Size * Spread / 100.0f;
		// 겹칠 때 깜빡이지 않게 카드마다 조금씩 앞뒤로 둡니다
		const FVector At(ScreenDropDistance + Index * 0.02f, Splat.Where.X, Splat.Where.Y - Down);
		const int32 Added = ScreenDrops->AddInstance(FTransform(Facing, At, FVector(Splat.bFlip ? -Scale : Scale, Scale, Scale)), false);
		const float CellData[2] = { (Splat.Cell % 2) * 0.5f, (Splat.Cell / 2) * 0.5f };
		ScreenDrops->SetCustomData(Added, CellData, true);
	}
}

void AWellGhost::ClearScreenDrops()
{
	Drops.Reset();
	if (!ScreenDrops) return;
	if (ScreenDrops->GetInstanceCount() > 0) ScreenDrops->ClearInstances();
	if (ScreenDrops->GetAttachParent() != Root) ScreenDrops->AttachToComponent(Root, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
}

void AWellGhost::TickChaseFlicker()
{
	const bool bChasing = Phase == EWellGhostPhase::Hunt || Phase == EWellGhostPhase::Grab;
	if (!bChasing || GetNetMode() == NM_DedicatedServer)
	{
		RestoreChaseLights();
		return;
	}

	const FVector Centre = GetActorLocation();
	const float Now = GetWorld()->GetTimeSeconds();
	if (Now >= NextChaseGatherTime)
	{
		// 귀신 근처에 새로 들어온 불빛(손전등 포함)을 찾습니다. 귀신 자신의 빨간 불은 뺍니다
		NextChaseGatherTime = Now + 0.25f;
		for (TObjectIterator<ULocalLightComponent> It; It; ++It)
		{
			ULocalLightComponent* Light = *It;
			if (Light->GetWorld() != GetWorld() || Light->GetOwner() == this || !Light->IsRegistered()) continue;
			if (FVector::Dist(Light->GetComponentLocation(), Centre) > ChaseFlickerRadius) continue;
			if (ChaseLights.ContainsByPredicate([Light](const FChaseLight& Entry) { return Entry.Light.Get() == Light; })) continue;
			ChaseLights.Add({ Light, Light->Intensity, Light->Intensity });
		}
	}

	// 가까울수록 자주 꺼집니다. 범위를 벗어난 불빛은 원래 밝기로 돌려놓습니다
	const float Time = GetServerTime();
	const int32 Step = FMath::FloorToInt(Time / ChaseFlickerInterval);
	for (int32 Index = ChaseLights.Num() - 1; Index >= 0; --Index)
	{
		FChaseLight& Entry = ChaseLights[Index];
		ULocalLightComponent* Light = Entry.Light.Get();
		if (!Light) { ChaseLights.RemoveAtSwap(Index); continue; }
		if (!FMath::IsNearlyEqual(Light->Intensity, Entry.Applied, 0.001f)) Entry.Base = Light->Intensity;

		const float Distance = FVector::Dist(Light->GetComponentLocation(), Centre);
		if (Distance > ChaseFlickerRadius)
		{
			Light->SetIntensity(Entry.Base);
			ClickFlashlight(Light, false);
			ChaseLights.RemoveAtSwap(Index);
			continue;
		}
		const float Closeness = 1.0f - Distance / FMath::Max(ChaseFlickerRadius, 1.0f);
		const uint32 Seed = HashCombine(GetTypeHash(Light), GetTypeHash(Step));
		const float Noise = FMath::Frac(FMath::Sin(static_cast<float>(Seed % 100000u) * 12.9898f + 4.1f) * 43758.5453f);
		// 쫓는 동안은 귀신이 훌쩍 다가오는 순간에만 다 같이 꺼지고, 줄에 막혀 노려볼 때는 깜빡이지 않습니다
		const bool bOut = Phase == EWellGhostPhase::Hunt ? bBlinkDark : Noise < FMath::Lerp(ChaseFlickerChanceFar, ChaseFlickerChanceNear, Closeness);
		const float Level = bOut ? FlickerLow : 1.0f;
		Entry.Applied = Entry.Base * Level;
		Light->SetIntensity(Entry.Applied);
		ClickFlashlight(Light, Level < 1.0f);
	}
}

void AWellGhost::RestoreChaseLights()
{
	for (const FChaseLight& Entry : ChaseLights)
	{
		ULocalLightComponent* Light = Entry.Light.Get();
		if (!Light) continue;
		// 그 사이 주인이 밝기를 바꿨으면 그 값을 그대로 둡니다
		Light->SetIntensity(FMath::IsNearlyEqual(Light->Intensity, Entry.Applied, 0.001f) ? Entry.Base : Light->Intensity);
		ClickFlashlight(Light, false);
	}
	ChaseLights.Reset();
}

void AWellGhost::ClickFlashlight(ULocalLightComponent* Light, bool bDark)
{
	// 손전등만 딸깍입니다. 손전등은 많아야 사람 수만큼이라 상태는 지우지 않고 둡니다
	if (!FlashlightClickSound || !Light || GetNetMode() == NM_DedicatedServer || !Cast<AFlashlightItem>(Light->GetOwner())) return;
	FFlashlightClick& State = FlashlightClicks.FindOrAdd(Light);
	if (State.bDark == bDark) return;
	State.bDark = bDark;

	// 꺼져 있거나 가방에 든 손전등은 빛이 안 보이니 소리도 내지 않습니다
	if (!Light->IsVisible()) return;

	// 빠르게 깜빡일 때는 몇 번 건너뛰어 다다닥 울리지 않게 합니다
	const float Now = GetWorld()->GetTimeSeconds();
	if (Now - State.LastClickTime < FlashlightClickMinInterval) return;
	State.LastClickTime = Now;
	UGameplayStatics::PlaySoundAtLocation(this, FlashlightClickSound, Light->GetComponentLocation(), FlashlightClickVolume);
}

FVector AWellGhost::GetEmergeLocation(float RevealTime) const
{
	const float Arrive = FlickerDuration;
	const float Alpha = EmergeTime > 0.0f ? FMath::Clamp((RevealTime - (Arrive - EmergeTime)) / EmergeTime, 0.0f, 1.0f) : 1.0f;
	// 처음엔 빠르게 솟구치고 끝에서 멈추듯 느려집니다
	const float Eased = 1.0f - FMath::Square(1.0f - Alpha);
	return FVector(WellOrigin) + FVector(0.0f, 0.0f, FMath::Lerp(-EmergeDepth, AppearHeight, Eased));
}

void AWellGhost::TickReveal()
{
	const float Time = GetServerTime() - RevealStartTime;

	if (!bEmerging && Time >= FlickerDuration - EmergeTime)
	{
		bEmerging = true;
		// 다른 컴퓨터는 우물 속 자리에서 바로 시작합니다(멀리서 미끄러져 오지 않게)
		if (!HasAuthority()) SetActorLocationAndRotation(ServerLocation, ServerRotation);
		SetActorHiddenInGame(false);
	}
	if (bEmerging && !bEmergeHeard)
	{
		bEmergeHeard = true;
		if (Time < FlickerDuration) PlayGhostSound(EmergeSound, FVector(WellOrigin));
	}

	if (!bLaughed)
	{
		bLaughed = true;
		if (Time < 1.5f) PlayGhostSound(LaughSound, FVector(WellOrigin) + FVector(0.0f, 0.0f, 100.0f), 1.0f, LaughPitch);
	}

	// 불이 깜빡이는 동안 전기가 지직거리다가, 암전되는 순간 뚝 끊깁니다
	if (!bFlickerStarted && Time >= 0.0f && Time < FlickerDuration - 0.2f && FlickerSound && GetNetMode() != NM_DedicatedServer)
	{
		bFlickerStarted = true;
		FlickerAudio->SetWorldLocation(FVector(WellOrigin) + FVector(0.0f, 0.0f, 100.0f));
		FlickerAudio->SetSound(FlickerSound);
		FlickerAudio->bOverrideAttenuation = true;
		FlickerAudio->AttenuationOverrides = USoundSourceSubsystem::MakeAttenuation(GhostSoundRadius);
		FlickerAudio->SetVolumeMultiplier(FlickerVolume);
		FlickerAudio->Play(FMath::Max(Time, 0.0f));
	}
	if (Time >= FlickerDuration && FlickerAudio->IsPlaying()) FlickerAudio->Stop();

	if (!bLightsGathered)
	{
		// 우물 근처의 모든 조명(손전등 포함)을 모아 원래 밝기를 기억해 둡니다
		bLightsGathered = true;
		for (TActorIterator<AActor> It(GetWorld()); It; ++It)
		{
			if (*It == this) continue;
			TInlineComponentArray<ULocalLightComponent*> Lights(*It);
			for (ULocalLightComponent* Light : Lights)
			{
				if (FVector::Dist(Light->GetComponentLocation(), WellOrigin) <= FlickerRadius)
					FlickerLights.Emplace(Light, Light->Intensity);
			}
		}
	}

	// 깜빡임은 점점 빨라지고, 끝나면 잠깐 완전히 어두워집니다
	float Level = 1.0f;
	if (Time >= FlickerDuration)
	{
		Level = 0.0f;
	}
	else if (Time > 0.0f)
	{
		const float Progress = Time / FlickerDuration;
		const float Interval = FMath::Lerp(0.45f, 0.04f, FMath::Pow(Progress, 1.3f));
		const int32 Step = FMath::FloorToInt(Time / Interval);
		const float Noise = FMath::Frac(FMath::Sin(Step * 12.9898f + 4.1f) * 43758.5453f);
		Level = Noise < 0.3f + 0.35f * Progress ? FlickerLow : 1.0f;
	}

	for (const TPair<TWeakObjectPtr<ULocalLightComponent>, float>& Entry : FlickerLights)
	{
		if (ULocalLightComponent* Light = Entry.Key.Get())
		{
			Light->SetIntensity(Entry.Value * Level);
			ClickFlashlight(Light, Level < 1.0f);
		}
	}

	// 암전: 근처에 있는 내 화면도 까맣게 합니다
	if (Time >= FlickerDuration && Time < FlickerDuration + BlackoutDuration && !bScreenDark)
	{
		for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
		{
			APlayerController* PC = It->Get();
			if (PC && PC->IsLocalController() && PC->PlayerCameraManager && PC->GetPawn()
				&& FVector::Dist(PC->GetPawn()->GetActorLocation(), WellOrigin) <= FlickerRadius)
			{
				// 게임 소리까지 뚝 끊깁니다. 음성 채팅은 그대로 들립니다
				bScreenDark = true;
				if (!bSoundCut)
				{
					bSoundCut = true;
					if (UPlayerOptionsSubsystem* Options = UGameInstance::GetSubsystem<UPlayerOptionsSubsystem>(GetGameInstance())) Options->SetGameSoundCut(true);
				}
			}
		}
	}
}

void AWellGhost::RestoreLights()
{
	if (!bLightsGathered || bLightsRestored) return;
	bLightsRestored = true;
	for (const TPair<TWeakObjectPtr<ULocalLightComponent>, float>& Entry : FlickerLights)
	{
		if (ULocalLightComponent* Light = Entry.Key.Get())
		{
			Light->SetIntensity(Entry.Value);
			ClickFlashlight(Light, false);
		}
	}
	FlickerLights.Reset();
}

void AWellGhost::RestoreSound()
{
	if (!bSoundCut || !GetWorld()) return;
	bSoundCut = false;
	if (UPlayerOptionsSubsystem* Options = UGameInstance::GetSubsystem<UPlayerOptionsSubsystem>(GetGameInstance()))
	{
		Options->SetGameSoundCut(false);
		UE_LOG(LogDimhallow, Log, TEXT("[WellGhost] %s blackout over, sound back"), *GetName());
	}
}

void AWellGhost::TickBlackout(float DeltaSeconds)
{
	if (GetNetMode() == NM_DedicatedServer) return;
	const bool bDark = Phase == EWellGhostPhase::Reveal && bScreenDark;
	if (!bDark) RestoreSound();
	BlackoutWeight = FMath::FInterpConstantTo(BlackoutWeight, bDark ? 1.0f : 0.0f, DeltaSeconds, 1.0f / (bDark ? 0.08f : 0.15f));
	BlackoutView->bEnabled = BlackoutWeight > 0.0f;
	if (!BlackoutView->bEnabled) return;

	// 맵이 정한 밝기에서 얼마나 내릴지 정합니다
	float Base = 0.0f;
	for (const IInterface_PostProcessVolume* Volume : GetWorld()->PostProcessVolumes)
	{
		const FPostProcessVolumeProperties View = Volume->GetProperties();
		if (View.bIsEnabled && View.bIsUnbound && View.Settings != &BlackoutView->Settings && View.Settings->bOverride_AutoExposureBias) Base = View.Settings->AutoExposureBias;
	}
	BlackoutView->Settings.AutoExposureBias = Base - BlackoutStops;
	BlackoutView->BlendWeight = BlackoutWeight;
}

void AWellGhost::ReleaseBody()
{
	if (!bBodyHeld) return;
	bBodyHeld = false;
	Mesh->SetRelativeTransform(BodyOffset);
}

void AWellGhost::TickBlink(float DeltaSeconds)
{
	if (GetNetMode() == NM_DedicatedServer) return;
	const bool bBlinks = Phase == EWellGhostPhase::Hunt && !bStaring && GetWorld()->GetTimeSeconds() >= ChokeLocalEnd && BlinkLitTime > 0.0f;
	const bool bWasDark = bBlinkDark;
	if (!bBlinks)
	{
		BlinkClock = 0.0f;
		bBlinkDark = false;
	}
	else
	{
		// 불이 켜져 있는 동안은 그 자리에 멈춰 서 있고, 꺼졌다 켜지면 그사이 날아온 자리에 서 있습니다
		if (BlinkClock <= 0.0f) HeldBody = Mesh->GetComponentTransform();
		BlinkClock += DeltaSeconds;
		if (BlinkClock >= BlinkLitTime + BlinkDarkTime)
		{
			BlinkClock = FMath::Max(FMath::Fmod(BlinkClock, BlinkLitTime + BlinkDarkTime), UE_KINDA_SMALL_NUMBER);
			HeldBody = Mesh->GetComponentTransform();
		}
		bBlinkDark = BlinkClock >= BlinkLitTime;
		bBodyHeld = true;
		Mesh->SetWorldTransform(HeldBody);
	}
	if (bWasDark != bBlinkDark)
	{
		Mesh->SetVisibility(!bBlinkDark, true);
		WellLight->SetVisibility(!bBlinkDark);
	}
}

void AWellGhost::TickEyeGlints(float Glow)
{
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!GlintMaterial && IrisMaterial)
	{
		GlintMaterial = UMaterialInstanceDynamic::Create(IrisMaterial->Parent, this);
		GlintMaterial->SetVectorParameterValue(TEXT("DiffuseColor"), FLinearColor::Black);
		for (UStaticMeshComponent* Glint : EyeGlints) Glint->SetMaterial(0, GlintMaterial);
	}
	if (!GlintMaterial || !PC || !PC->PlayerCameraManager) return;
	GlintMaterial->SetVectorParameterValue(TEXT("EmissiveColor"), EyeGlintColor * Glow);
	const FVector Eyes = PC->PlayerCameraManager->GetCameraLocation();
	for (int32 Index = 0; Index < EyeGlints.Num(); ++Index)
	{
		UStaticMeshComponent* Glint = EyeGlints[Index];
		// 멀수록 크게 해서 멀리서도 빨간 점으로 보이게 하고, 가까이서는 진짜 눈만 남깁니다
		const float Distance = FVector::Dist(Eyes, Glint->GetComponentLocation());
		const float Size = FMath::Min(Distance * EyeGlintSize, 6.0f) * FMath::Clamp((Distance - EyeGlintNear) / 200.0f, 0.0f, 1.0f);
		const bool bShow = Glow > 0.01f && Size > 0.1f;
		Glint->SetHiddenInGame(!bShow);
		if (!bShow) continue;
		const float Side = EyeGlintPlace.X * FMath::Clamp(Distance / 900.0f, 1.0f, EyeGlintSpread);
		Glint->SetRelativeLocation(HeadRestPose.InverseTransformPosition(FVector(Index == 0 ? Side : -Side, EyeGlintPlace.Y, EyeGlintPlace.Z)));
		Glint->SetWorldScale3D(FVector(Size / 100.0f));
	}
}

void AWellGhost::SetPhase(EWellGhostPhase NewPhase)
{
	Phase = NewPhase;
	bStaring = false;
	PhaseStartTime = GetWorld()->GetTimeSeconds();
	OnRep_Phase();
	ForceNetUpdate();
	UE_LOG(LogDimhallow, Log, TEXT("[WellGhost] %s phase %d"), *GetName(), static_cast<int32>(NewPhase));
}

void AWellGhost::MoveGhostTo(const FVector& Location, const FRotator& Rotation)
{
	SetActorLocationAndRotation(Location, Rotation);
	ServerLocation = Location;
	ServerRotation = Rotation;
}

void AWellGhost::TickServer(float DeltaSeconds)
{
	const float Elapsed = GetWorld()->GetTimeSeconds() - PhaseStartTime;
	switch (Phase)
	{
	case EWellGhostPhase::Reveal:
	{
		// 솟아오르기 직전 가장 가까운 사람 쪽으로 방향을 정하고, 올라오는 동안에는 그대로 둡니다
		MoveGhostTo(GetEmergeLocation(GetServerTime() - RevealStartTime), FRotator(0.0f, bEmerging ? GetActorRotation().Yaw : GetNearestPlayerYaw(), 0.0f));
		// 깜빡임이 중간쯤 빨라졌을 때 손잡이를 놓치고 줄이 풀려 내려갑니다
		if (!bReleased && Elapsed >= FlickerDuration * ReleaseAtFraction)
		{
			bReleased = true;
			if (Winch) Winch->ReleaseForGhostOnServer();
		}
		if (Elapsed >= FlickerDuration + BlackoutDuration)
		{
			if (Winch) Winch->SetLeashGhostOnServer(this);
			SetPhase(EWellGhostPhase::Appear);
		}
		break;
	}

	case EWellGhostPhase::Appear:
		if (Elapsed >= IdleHoldTime) SetPhase(EWellGhostPhase::Hunt);
		break;

	case EWellGhostPhase::Hunt:
		TickHunt(DeltaSeconds);
		break;

	case EWellGhostPhase::Grab:
		if (!IsValid(Victim) || Victim->GetCaptor() != this) { FinishCatch(); break; }
		// 잡은 자리에 떠서 붙든 사람을 마주 봅니다. 응시하고, 고개를 꺾고, 비명을 지른 뒤 다이빙합니다
		MoveGhostTo(GrabSpot, FRotator(0.0f, (Victim->GetActorLocation() - GrabSpot).GetSafeNormal2D().Rotation().Yaw, 0.0f));
		// 응시가 끝나면 고개를 돌리기 시작하며 바로 날아갑니다. 고개 꺾임과 비명은 날아가는 동안 이어집니다
		if (Elapsed >= GrabStareTime) SetPhase(EWellGhostPhase::Dive);
		break;

	case EWellGhostPhase::Dive:
		TickDive(DeltaSeconds);
		break;

	case EWellGhostPhase::Hang:
		TickHang();
		break;

	case EWellGhostPhase::Return:
	{
		// 우물 위로 돌아간 뒤 우물 속으로 가라앉아 사라집니다
		const FVector Above = FVector(WellOrigin) + FVector(0.0f, 0.0f, AppearHeight);
		const FVector Goal = bSinking ? FVector(WellOrigin) - FVector(0.0f, 0.0f, SinkDepth) : Above;
		const FVector Next = FMath::VInterpConstantTo(GetActorLocation(), Goal, DeltaSeconds, ReturnSpeed);
		MoveGhostTo(Next, FRotator(0.0f, GetActorRotation().Yaw, 0.0f));
		if (Next.Equals(Goal, 1.0f))
		{
			if (!bSinking) { bSinking = true; break; }
			UE_LOG(LogDimhallow, Log, TEXT("[WellGhost] %s went back into the well"), *GetName());
			if (Winch) Winch->SetLeashGhostOnServer(nullptr);
			Destroy();
		}
		break;
	}
	}
}

float AWellGhost::GetNearestPlayerYaw() const
{
	float Best = TNumericLimits<float>::Max();
	float Yaw = GetActorRotation().Yaw;
	for (TActorIterator<ADimhallowCharacter> It(GetWorld()); It; ++It)
	{
		if (It->IsOutOfPlay()) continue;
		const FVector To = It->GetActorLocation() - FVector(WellOrigin);
		if (To.Size2D() < Best && To.Size2D() > 1.0f) { Best = To.Size2D(); Yaw = To.Rotation().Yaw; }
	}
	return Yaw;
}

void AWellGhost::TickHunt(float DeltaSeconds)
{
	const float Now = GetWorld()->GetTimeSeconds();

	// 쫓을 사람: 목줄이 닿는 사람 중 귀신에게 가장 가까운 사람. 아무도 닿지 않으면 가장 가까운 사람을 줄 끝에서 노려봅니다
	Target = nullptr;
	ADimhallowCharacter* Watched = nullptr;
	bool bAnyoneNear = false;
	float Best = TNumericLimits<float>::Max(), BestWatched = StareRadius;
	const FVector Anchor = GetLeashAnchor();
	const FVector NeckOffset = GetNeckLocation() - GetActorLocation();
	const float Reach = LeashLength + (bStaring ? -StareReleaseMargin : CatchRadius * 0.8f);
	for (TActorIterator<ADimhallowCharacter> It(GetWorld()); It; ++It)
	{
		if (It->IsOutOfPlay()) continue;
		bAnyoneNear |= FVector::Dist2D(It->GetActorLocation(), WellOrigin) <= LeaveRadius;
		const float Distance = FVector::Dist(It->GetActorLocation(), GetActorLocation());
		// 다른 괴물에게 잡혀 있는 사람은 잡을 수 없으므로 쫓지 않고, 놓여날 때까지 지켜봅니다
		const FVector Chest = It->GetActorLocation() + FVector(0.0f, 0.0f, ChaseHeight);
		if (!It->IsBeingExecuted() && FVector::Dist(Chest + NeckOffset, Anchor) <= Reach && Distance < Best) { Best = Distance; Target = *It; }
		if (Distance < BestWatched) { BestWatched = Distance; Watched = *It; }
	}

	// 아무도 가까이 없는 채로 오래 지나면 우물로 돌아갑니다
	LonelyTime = bAnyoneNear ? 0.0f : LonelyTime + DeltaSeconds;
	if (LonelyTime >= LeaveTime)
	{
		SetPhase(EWellGhostPhase::Return);
		return;
	}
	if (Now < ChokeEndTime) return;
	const bool bReachable = Target != nullptr;
	if (bReachable) bStaring = false;
	else if (!Watched) bStaring = true;
	if (!bReachable && bStaring)
	{
		// 줄 끝에 떠서 닿지 않는 사람을 가만히 쳐다봅니다. 누구든 줄이 닿는 곳에 들어오면 바로 다시 덮칩니다
		if (Watched)
		{
			const FRotator Facing(0.0f, (Watched->GetActorLocation() - GetActorLocation()).GetSafeNormal2D().Rotation().Yaw, 0.0f);
			MoveGhostTo(GetActorLocation(), FMath::RInterpTo(GetActorRotation(), Facing, DeltaSeconds, StareTurnSpeed));
		}
		return;
	}
	if (!bReachable) Target = Watched;

	const FVector Goal = Target->GetActorLocation() + FVector(0.0f, 0.0f, ChaseHeight);
	FVector Next = FMath::VInterpConstantTo(GetActorLocation(), Goal, DeltaSeconds, FlySpeed);
	const float Yaw = (Goal - GetActorLocation()).GetSafeNormal2D().Rotation().Yaw;

	// 목에 걸린 줄은 도르래에서 LeashLength까지만 늘어납니다
	const FVector FromAnchor = Next + NeckOffset - Anchor;
	if (FromAnchor.Size() > LeashLength)
	{
		const FVector Direction = FromAnchor.GetSafeNormal();
		if (Now >= NextChokeTime)
		{
			// 켁: 줄에 걸려 뒤로 홱 당겨지고 잠깐 버둥거립니다
			Next = Anchor + Direction * (LeashLength - ChokeYank) - NeckOffset;
			ChokeEndTime = Now + ChokeDuration;
			NextChokeTime = Now + ChokeCooldown;
			MulticastChoke();
		}
		else
		{
			Next = Anchor + Direction * LeashLength - NeckOffset;
			if (!bReachable) bStaring = true;
		}
	}
	MoveGhostTo(Next, FRotator(0.0f, Yaw, 0.0f));

	if (FVector::Dist(GetActorLocation(), Goal) <= CatchRadius) Catch(Target);
}

void AWellGhost::Catch(ADimhallowCharacter* Caught)
{
	if (!IsValid(Caught) || Caught->IsOutOfPlay() || Caught->IsBeingExecuted()) return;
	Victim = Caught;
	// 조작을 잠그고 시선을 귀신에게 돌립니다(다른 괴물 처형과 같은 방식)
	Victim->BeginExecutionOnServer(this);
	// 귀신은 그 자리에 멈추고, 사람이 귀신 손으로 끌려옵니다(TickVictim)
	GrabSpot = GetActorLocation();
	UE_LOG(LogDimhallow, Warning, TEXT("[WellGhost] %s caught %s"), *GetName(), *GetNameSafe(Victim));
	SetPhase(EWellGhostPhase::Grab);
}

void AWellGhost::TickDive(float DeltaSeconds)
{
	if (!IsValid(Victim) || Victim->GetCaptor() != this) { FinishCatch(); return; }

	// 우물 위로 넘어간 뒤 곧장 아래로, 사람이 매달릴 깊이까지 머리부터 내려갑니다
	const FVector Above = FVector(WellOrigin) + FVector(0.0f, 0.0f, DiveRise);
	const float HangCentreZ = GetLeashAnchor().Z - HangRopeLength - HangHeadOffset;
	const FVector Bottom(WellOrigin.X, WellOrigin.Y, HangCentreZ - VictimTrail);
	const FVector Goal = bSinking ? Bottom : Above;
	const FVector Next = FMath::VInterpConstantTo(GetActorLocation(), Goal, DeltaSeconds, DiveSpeed);
	const FVector Heading = (Goal - GetActorLocation()).GetSafeNormal();
	// 머리(+Z)가 나아가는 쪽을 향하므로 내려갈 때는 거꾸로 뒤집힙니다
	FRotator Turned = Heading.IsNearlyZero() ? GetActorRotation() : FRotationMatrix::MakeFromZX(Heading, GetActorForwardVector()).Rotator();
	// 잡은 자세는 몸이 앞으로 기울어 있으므로, 몸통(엉덩이에서 머리)이 곧장 나아가는 쪽을 향하게 그만큼 더 돌립니다. 우물로는 수직으로 꽂힙니다
	static const FName HipsBone(TEXT("Hips")), HeadBone(TEXT("Head"));
	if (!Heading.IsNearlyZero() && Mesh && Mesh->GetBoneIndex(HipsBone) != INDEX_NONE && Mesh->GetBoneIndex(HeadBone) != INDEX_NONE)
	{
		const FVector LocalBody = GetActorQuat().UnrotateVector(Mesh->GetBoneLocation(HeadBone) - Mesh->GetBoneLocation(HipsBone)).GetSafeNormal();
		if (!LocalBody.IsNearlyZero()) Turned = (Turned.Quaternion() * FQuat::FindBetweenNormals(LocalBody, FVector::UpVector)).Rotator();
	}
	MoveGhostTo(Next, FMath::RInterpTo(GetActorRotation(), Turned, DeltaSeconds, 8.0f));

	if (!Next.Equals(Goal, 1.0f)) return;
	if (!bSinking) { bSinking = true; return; }

	// 바닥에 닿으면 귀신은 사라지고 사람은 목에 줄이 감긴 채 매달립니다(줄은 계속 이 귀신을 통해 사람 목을 따라갑니다)
	bSinking = false;
	if (Winch) Winch->BeginHangOnServer(HangRopeLength);
	HangStartTime = GetServerTime();
	// 숨은 귀신 자리를 우물 위쪽에 두어 매달린 사람이 우물 입구를 올려다보게 합니다
	MoveGhostTo(FVector(WellOrigin) + FVector(0.0f, 0.0f, 250.0f), FRotator::ZeroRotator);
	SetPhase(EWellGhostPhase::Hang);
}

void AWellGhost::TickHang()
{
	if (!IsValid(Victim) || Victim->GetCaptor() != this) { FinishCatch(); return; }

	// 손잡이로 거의 끝까지 감아 올리면 살아납니다. 쓰러진 채로 우물 옆에 놓여 구급상자가 필요합니다
	if (Winch && Winch->GetRopeLength() <= RescueRopeLength)
	{
		ADimhallowCharacter* Saved = Victim;
		const FVector Spot = Winch->GetActorTransform().TransformPosition(RescueSpot)
			+ FVector(0.0f, 0.0f, Saved->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 5.0f);
		Saved->SetActorLocationAndRotation(Spot, FRotator(0.0f, Saved->GetActorRotation().Yaw, 0.0f), false, nullptr, ETeleportType::TeleportPhysics);
		Saved->EndExecutionOnServer();
		Saved->DownPlayer();
		MulticastRescued(Saved->GetActorLocation());
		UE_LOG(LogDimhallow, Log, TEXT("[WellGhost] %s was wound up alive"), *GetNameSafe(Saved));
		FinishCatch();
		return;
	}

	// 시간 안에 못 구하면 영구 사망하고 관전으로 넘어갑니다
	if (GetServerTime() - HangStartTime >= HangTime)
	{
		ADimhallowCharacter* Dead = Victim;
		Dead->EndExecutionOnServer();
		Dead->KillPlayer();
		UE_LOG(LogDimhallow, Log, TEXT("[WellGhost] %s died hanging in the well"), *GetNameSafe(Dead));
		FinishCatch();
	}
}

void AWellGhost::FinishCatch()
{
	if (IsValid(Victim) && Victim->GetCaptor() == this) Victim->EndExecutionOnServer();
	if (Winch) Winch->SetLeashGhostOnServer(nullptr);
	UE_LOG(LogDimhallow, Log, TEXT("[WellGhost] %s is gone for good"), *GetName());
	Destroy();
}

void AWellGhost::TickVictim()
{
	if (!IsValid(Victim) || Victim->GetCaptor() != this)
	{
		StopVictimStruggle();
		return;
	}

	// 귀신 손에 붙들린 동안은 팔을 떼어내려 버둥거리고, 매달린 동안은 목을 잡고 버둥거립니다(모든 컴퓨터에서 각자).
	// 다른 코드가 애니메이션을 다시 초기화하면 재생이 비므로, 비어 있으면 매 틱 다시 겁니다
	const bool bHeld = Phase == EWellGhostPhase::Grab || Phase == EWellGhostPhase::Dive;
	UAnimSequenceBase* VictimAnimation = bHeld ? HeldStruggleAnimation.Get() : StruggleAnimation.Get();
	if (VictimAnimation && (bHeld || Phase == EWellGhostPhase::Hang))
	{
		if (USkeletalMeshComponent* VictimBody = Victim->GetMesh())
		{
			if (!bVictimStruggling)
			{
				// 잡힌 본인 화면에서는 자기 3인칭 몸이 안 그려져 포즈가 멈추므로, 올가미·줄이 목을 따라가도록 늘 포즈를 갱신합니다
				VictimTickOption = VictimBody->VisibilityBasedAnimTickOption;
				VictimBody->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
				bVictimStruggling = true;
			}
			const UAnimSingleNodeInstance* Single = VictimBody->GetSingleNodeInstance();
			if (VictimBody->GetAnimationMode() != EAnimationMode::AnimationSingleNode || !Single || Single->GetAnimationAsset() != VictimAnimation)
			{
				VictimBody->PlayAnimation(VictimAnimation, true);
				// 바뀐 자세를 바로 뼈에 반영합니다. 안 그러면 잡힌 첫 프레임에 손 위치를 옛 자세로 재서 몸이 튑니다
				VictimBody->TickAnimation(0.0f, false);
				VictimBody->RefreshBoneTransforms();
			}
		}
	}

	// 카메라는 1인칭 몸의 머리에 붙어 있으므로, 붙들린 동안은 1인칭 몸도 같은 동작을 해 눈이 실제 머리 자리(귀신 얼굴 앞)에 오게 합니다
	USkeletalMeshComponent* ViewBody = Victim->GetFirstPersonMesh();
	if (bHeld && HeldStruggleAnimation && ViewBody)
	{
		bVictimViewPosed = true;
		const UAnimSingleNodeInstance* ViewSingle = ViewBody->GetSingleNodeInstance();
		if (ViewBody->GetAnimationMode() != EAnimationMode::AnimationSingleNode || !ViewSingle || ViewSingle->GetAnimationAsset() != HeldStruggleAnimation)
		{
			ViewBody->PlayAnimation(HeldStruggleAnimation, true);
			// 3인칭 몸과 같은 박자로 버둥거립니다
			if (const USkeletalMeshComponent* VictimBody = Victim->GetMesh())
				if (const UAnimSingleNodeInstance* BodySingle = VictimBody->GetSingleNodeInstance())
					ViewBody->SetPosition(BodySingle->GetCurrentTime(), false);
			// 머리에 붙은 카메라가 잡힌 첫 프레임부터 새 자세의 머리 자리에 오게 바로 반영합니다
			ViewBody->TickAnimation(0.0f, false);
			ViewBody->RefreshBoneTransforms();
		}
	}
	else
	{
		StopVictimViewPose();
	}

	if (bHeld)
	{
		HoldVictim();
	}
	else if (Phase == EWellGhostPhase::Hang && Winch)
	{
		Victim->SetActorLocationAndRotation(Winch->GetRopeEnd() - FVector(0.0f, 0.0f, HangHeadOffset),
			FRotator(0.0f, Victim->GetActorRotation().Yaw, 0.0f), false, nullptr, ETeleportType::TeleportPhysics);
	}

	// 아래는 잡힌 사람 시점이 보이는 화면에서만
	APlayerController* Viewer = Victim->GetFirstPersonViewer();
	APlayerCameraManager* Camera = Viewer ? Viewer->PlayerCameraManager.Get() : nullptr;
	if (!Camera) return;

	// 우물 바닥을 내려다보는 동안은 머리부터 앞서 내려가는 귀신이 바닥을 가리지 않게, 잡힌 사람 화면에서만 귀신을 숨깁니다
	const bool bLookingDown = Phase == EWellGhostPhase::Dive && Camera->GetCameraLocation().Z < WellOrigin.Z - LookDownDepth;
	if (bLookingDown && !bHiddenFromVictim && Mesh)
	{
		bHiddenFromVictim = true;
		Viewer->HiddenPrimitiveComponents.AddUnique(Mesh);
	}
	else if (!bLookingDown)
	{
		ShowToVictim();
	}

	const bool bDeep = Victim->GetActorLocation().Z < WellOrigin.Z - BlackoutDepth;
	if (!bVictimDark && ((Phase == EWellGhostPhase::Dive && bDeep) || Phase == EWellGhostPhase::Hang))
	{
		bVictimDark = true;
		Camera->StartCameraFade(0.0f, 1.0f, 0.1f, FLinearColor::Black, false, true);
	}
	if (Phase != EWellGhostPhase::Hang) return;

	// 정신이 들면 매달려 있고, 남은 시간이 줄수록 화면 가장자리가 어두워집니다
	const float Hung = GetServerTime() - HangStartTime;
	if (!bVictimWoke && Hung >= HangDarkTime)
	{
		bVictimWoke = true;
		Camera->StartCameraFade(1.0f, 0.0f, WakeFadeTime, FLinearColor::Black, false, false);
	}
	HangVignette->bEnabled = true;
	HangVignette->Settings.VignetteIntensity = FMath::Lerp(VignetteStart, VignetteEnd, FMath::Clamp(Hung / FMath::Max(HangTime, 0.1f), 0.0f, 1.0f));
}

void AWellGhost::HoldVictim()
{
	USkeletalMeshComponent* VictimBody = Victim->GetMesh();
	if (!VictimBody || !Mesh) return;
	static const FName LeftHand(TEXT("LeftHand")), RightHand(TEXT("RightHand")), LeftArm(TEXT("upperarm_l")), RightArm(TEXT("upperarm_r"));

	const float Now = GetWorld()->GetTimeSeconds();
	if (HoldStartTime < 0.0f)
	{
		HoldStartTime = Now;
		// 시선은 사람이 먼저 틱한 뒤 귀신이 정합니다
		AddTickPrerequisiteActor(Victim);
		HoldFrom = Victim->GetActorTransform();
	}

	// 귀신을 마주 보고 뒤로 젖힌 자세. 귀신이 뒤집혀 다이빙하면 같이 뒤집힙니다
	const FQuat WantRotation = GetActorQuat() * FRotator(GrabLeanBack, 180.0f, 0.0f).Quaternion();
	Victim->SetActorRotation(WantRotation, ETeleportType::TeleportPhysics);
	// 귀신 손바닥에 위팔이 오도록 몸을 옮깁니다(애니메이션으로 몸이 움직여도 매 틱 다시 맞춥니다)
	const FVector Palms = (Mesh->GetBoneLocation(LeftHand) + Mesh->GetBoneLocation(RightHand)) * 0.5f + GetActorForwardVector() * PalmReach;
	const FVector Grip = (VictimBody->GetBoneLocation(LeftArm) + VictimBody->GetBoneLocation(RightArm)) * 0.5f - Victim->GetActorUpVector() * GripDrop;
	// 손 위치보다 조금 더 귀신 얼굴 쪽으로 붙입니다
	const FVector WantLocation = Victim->GetActorLocation() + (Palms - Grip) - GetActorForwardVector() * FaceCloseIn;

	// GrabPullTime이 0이면 잡힌 순간 바로 귀신 손에 붙습니다. 0보다 크면 서 있던 자리에서 부드럽게 끌려옵니다
	const float Alpha = GrabPullTime > 0.0f ? FMath::SmoothStep(0.0f, 1.0f, (Now - HoldStartTime) / GrabPullTime) : 1.0f;
	const FQuat Rotation = FQuat::Slerp(HoldFrom.GetRotation(), WantRotation, Alpha);
	const FVector Location = FMath::Lerp(HoldFrom.GetLocation(), WantLocation, Alpha);
	Victim->SetActorLocationAndRotation(Location, Rotation, false, nullptr, ETeleportType::TeleportPhysics);
}

void AWellGhost::StopVictimViewPose()
{
	if (!bVictimViewPosed) return;
	bVictimViewPosed = false;
	if (IsValid(Victim))
		if (USkeletalMeshComponent* ViewBody = Victim->GetFirstPersonMesh()) ViewBody->SetAnimationMode(EAnimationMode::AnimationBlueprint);
}

void AWellGhost::StopVictimStruggle()
{
	StopVictimViewPose();
	if (!bVictimStruggling) return;
	bVictimStruggling = false;
	if (IsValid(Victim))
		if (USkeletalMeshComponent* VictimBody = Victim->GetMesh()) VictimBody->VisibilityBasedAnimTickOption = VictimTickOption;
	// 쓰러지면 기어가는 모션, 죽으면 래그돌이 몸을 맡으므로 그때는 건드리지 않습니다
	if (IsValid(Victim) && !Victim->IsDowned() && !Victim->IsDead())
		if (USkeletalMeshComponent* VictimBody = Victim->GetMesh()) VictimBody->SetAnimationMode(EAnimationMode::AnimationBlueprint);
}

void AWellGhost::ShowToVictim()
{
	if (!bHiddenFromVictim) return;
	bHiddenFromVictim = false;
	if (IsValid(Victim))
		if (APlayerController* Viewer = Victim->GetFirstPersonViewer()) Viewer->HiddenPrimitiveComponents.Remove(Mesh);
}

void AWellGhost::ClearVictimScreen()
{
	ShowToVictim();
	HangVignette->bEnabled = false;
	if (!bVictimDark || !IsValid(Victim)) return;
	bVictimDark = false;
	if (APlayerController* Viewer = Victim->GetFirstPersonViewer())
		if (Viewer->PlayerCameraManager) Viewer->PlayerCameraManager->StopCameraFade();
}

void AWellGhost::MulticastChoke_Implementation()
{
	UE_LOG(LogDimhallow, Log, TEXT("[WellGhost] %s chokes on the rope"), *GetName());
	ChokeLocalEnd = GetWorld()->GetTimeSeconds() + ChokeDuration;
	PlayGhostSound(ChokeSound, GetNeckLocation(), 1.0f, ChokePitch);
}

void AWellGhost::MulticastRescued_Implementation(FVector_NetQuantize Location)
{
	PlayGhostSound(RescueSound, Location);
}

void AWellGhost::PlayGhostSound(USoundBase* Sound, const FVector& Location, float Volume, float Pitch)
{
	if (!Sound || GetNetMode() == NM_DedicatedServer) return;
	if (!GhostAttenuation)
	{
		GhostAttenuation = NewObject<USoundAttenuation>(this);
		GhostAttenuation->Attenuation = USoundSourceSubsystem::MakeAttenuation(GhostSoundRadius);
	}
	UGameplayStatics::PlaySoundAtLocation(this, Sound, Location, FRotator::ZeroRotator, Volume, Pitch, 0.0f, GhostAttenuation);
}

void AWellGhost::PlayPhaseSounds()
{
	if (Phase == SoundPhase || GetNetMode() == NM_DedicatedServer) return;
	SoundPhase = Phase;
	const float Now = GetWorld()->GetTimeSeconds();

	if (Phase != EWellGhostPhase::Reveal && FlickerAudio->IsPlaying()) FlickerAudio->Stop();
	if (Phase != EWellGhostPhase::Hang && HangEchoAudio->IsPlaying()) HangEchoAudio->FadeOut(1.0f, 0.0f);

	switch (Phase)
	{
	case EWellGhostPhase::Grab:
		// 얼굴을 맞대고 쳐다보는 동안 숨을 몰아쉽니다. 검은 물·다이빙 소리는 이번 잡기에서 다시 납니다
		bVomitHeard = false;
		bDiveHeard = false;
		PlayGhostSound(StareSound, GetFacePoint());
		break;

	case EWellGhostPhase::Hang:
		// 바닥에 매달린 사람 주변으로 물속 같은 울림이 깔리고, 가끔 켁켁거리고 도르래가 삐걱입니다
		NextHangChoke = Now + FMath::FRandRange(0.8f, 1.6f);
		NextHangCreak = Now + FMath::FRandRange(HangCreakInterval.X, HangCreakInterval.Y) * 0.5f;
		if (HangEchoSound)
		{
			HangEchoAudio->SetSound(HangEchoSound);
			HangEchoAudio->bOverrideAttenuation = true;
			HangEchoAudio->AttenuationOverrides = USoundSourceSubsystem::MakeAttenuation(HangEchoRadius);
			HangEchoAudio->SetVolumeMultiplier(HangEchoVolume);
			HangEchoAudio->FadeIn(1.5f, 1.0f);
		}
		break;

	case EWellGhostPhase::Return:
		// 숨을 내쉬며 우물로 돌아갑니다. 숨소리는 귀신을 따라 움직입니다
		bBubblesHeard = false;
		if (ReturnBreathSound)
		{
			if (!GhostAttenuation)
			{
				GhostAttenuation = NewObject<USoundAttenuation>(this);
				GhostAttenuation->Attenuation = USoundSourceSubsystem::MakeAttenuation(GhostSoundRadius);
			}
			UGameplayStatics::SpawnSoundAttached(ReturnBreathSound, Root, NAME_None, FVector::ZeroVector, EAttachLocation::KeepRelativeOffset,
				true, 1.0f, 1.0f, 0.0f, GhostAttenuation);
		}
		break;

	default: break;
	}
}

void AWellGhost::TickSounds(float DeltaSeconds)
{
	if (GetNetMode() == NM_DedicatedServer) return;
	const float Now = GetWorld()->GetTimeSeconds();
	const FVector Ghost = GetActorLocation();

	// 다이빙: 우물 입구 아래로 꽂히는 순간 한 번
	if (Phase == EWellGhostPhase::Dive && !bDiveHeard && Ghost.Z < WellOrigin.Z + 50.0f)
	{
		bDiveHeard = true;
		PlayGhostSound(DiveSound, FVector(WellOrigin));
	}

	// 복귀: 우물 속으로 가라앉을 때 물거품
	if (Phase == EWellGhostPhase::Return && !bBubblesHeard && Ghost.Z < WellOrigin.Z)
	{
		bBubblesHeard = true;
		PlayGhostSound(ReturnBubbleSound, FVector(WellOrigin));
	}

	// 매달림: 울림은 매달린 사람을 따라가고, 켁켁거림과 도르래 삐걱임은 가끔씩 납니다
	if (Phase == EWellGhostPhase::Hang && IsValid(Victim))
	{
		const FVector Body = Victim->GetActorLocation();
		HangEchoAudio->SetWorldLocation(Body);
		if (Now >= NextHangChoke)
		{
			NextHangChoke = Now + FMath::FRandRange(HangChokeInterval.X, HangChokeInterval.Y);
			PlayGhostSound(HangChokeSound, Body);
		}
		if (Now >= NextHangCreak)
		{
			NextHangCreak = Now + FMath::FRandRange(HangCreakInterval.X, HangCreakInterval.Y);
			PlayGhostSound(HangCreakSound, GetLeashAnchor(), 0.8f, FMath::FRandRange(0.85f, 1.05f));
		}
	}

	// 추격 음악: 쫓는 동안 깔리고, 귀신이 가까울수록 쿵쾅 심장 쪽으로 넘어갑니다. 우물에서 멀리 있으면 들리지 않습니다
	const bool bChasing = Phase == EWellGhostPhase::Hunt && !bStaring;
	ChaseLevel = FMath::FInterpConstantTo(ChaseLevel, bChasing ? 1.0f : 0.0f, DeltaSeconds, 1.0f / FMath::Max(ChaseFadeTime, 0.01f));
	if (ChaseLevel <= 0.0f || !ChaseSoftSound || !ChaseHeavySound)
	{
		if (ChaseSoftAudio->IsPlaying()) ChaseSoftAudio->Stop();
		if (ChaseHeavyAudio->IsPlaying()) ChaseHeavyAudio->Stop();
		return;
	}
	if (!ChaseSoftAudio->IsPlaying() || !ChaseHeavyAudio->IsPlaying())
	{
		// 둘을 같은 순간에 틀어야 박자가 맞습니다
		ChaseSoftAudio->SetSound(ChaseSoftSound);
		ChaseHeavyAudio->SetSound(ChaseHeavySound);
		ChaseSoftAudio->Play();
		ChaseHeavyAudio->Play();
	}
	FVector Listener = Ghost;
	if (const APlayerController* PC = GetWorld()->GetFirstPlayerController(); PC && PC->PlayerCameraManager)
		Listener = PC->PlayerCameraManager->GetCameraLocation();
	const float Distance = FVector::Dist(Listener, Ghost);
	const float Heavy = FMath::Clamp((ChaseSoftDistance - Distance) / FMath::Max(ChaseSoftDistance - ChaseHeavyDistance, 1.0f), 0.0f, 1.0f);
	const float Hear = FMath::Clamp((GhostSoundRadius - Distance) / FMath::Max(ChaseFadeDistance, 1.0f), 0.0f, 1.0f);
	const float Volume = ChaseVolume * ChaseLevel * Hear;
	// 0으로 두면 엔진이 소리를 꺼 버려 박자가 어긋나므로 아주 작게 남겨 둡니다
	ChaseSoftAudio->SetVolumeMultiplier(FMath::Max(Volume * (1.0f - Heavy), 0.001f));
	ChaseHeavyAudio->SetVolumeMultiplier(FMath::Max(Volume * Heavy, 0.001f));
}
