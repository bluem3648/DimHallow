// Copyright Epic Games, Inc. All Rights Reserved.

#include "Monster/WellGhost.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/LocalLightComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Animation/AnimSequenceBase.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "Components/StaticMeshComponent.h"
#include "Dimhallow.h"
#include "DimhallowCharacter.h"
#include "EngineUtils.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "Interaction/WellWinchActor.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Net/UnrealNetwork.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

AWellGhost::AWellGhost()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	bAlwaysRelevant = true;
	SetNetUpdateFrequency(30.0f);

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	// 임시 모델: 꼬리가 아래로 늘어진 고깔 몸통과 공 머리
	static ConstructorHelpers::FObjectFinder<UStaticMesh> ConeMesh(TEXT("/Engine/BasicShapes/Cone.Cone"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"));

	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	Body->SetupAttachment(Root);
	Body->SetStaticMesh(ConeMesh.Object);
	Body->SetRelativeLocationAndRotation(FVector(0.0f, 0.0f, -20.0f), FRotator(180.0f, 0.0f, 0.0f));
	Body->SetRelativeScale3D(FVector(0.55f, 0.55f, 1.5f));
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Body->SetCanEverAffectNavigation(false);

	Head = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Head"));
	Head->SetupAttachment(Root);
	Head->SetStaticMesh(SphereMesh.Object);
	Head->SetRelativeLocation(FVector(0.0f, 0.0f, 85.0f));
	Head->SetRelativeScale3D(FVector(0.32f, 0.3f, 0.38f));
	Head->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Head->SetCanEverAffectNavigation(false);

	WellLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("WellLight"));
	WellLight->SetupAttachment(Root);
	WellLight->SetUsingAbsoluteLocation(true);
	WellLight->SetIntensityUnits(ELightUnits::Candelas);
	WellLight->SetIntensity(60.0f);
	WellLight->SetAttenuationRadius(900.0f);
	WellLight->SetLightColor(FLinearColor(1.0f, 0.04f, 0.02f));
	WellLight->SetCastShadows(false);

	HangVignette = CreateDefaultSubobject<UPostProcessComponent>(TEXT("HangVignette"));
	HangVignette->SetupAttachment(Root);
	HangVignette->bUnbound = true;
	HangVignette->bEnabled = false;
	HangVignette->Priority = 10.0f;
	HangVignette->Settings.bOverride_VignetteIntensity = true;

	static ConstructorHelpers::FObjectFinder<USoundBase> Laugh(TEXT("/Game/Monster/Kidnapper/S_Kidnapper_Laugh_01.S_Kidnapper_Laugh_01"));
	static ConstructorHelpers::FObjectFinder<USoundBase> Choke(TEXT("/Game/Audio/Monster/FaceClinger/FC_Pull.FC_Pull"));
	LaughSound = Laugh.Object;
	ChokeSound = Choke.Object;
	static ConstructorHelpers::FObjectFinder<USoundBase> Scream(TEXT("/Game/Audio/Monster/FaceClinger/FC_Execute_01.FC_Execute_01"));
	JumpscareSound = Scream.Object;
	static ConstructorHelpers::FObjectFinder<UAnimSequenceBase> Struggle(TEXT("/Game/Characters/Player/Anims/A_Player_HangStruggle.A_Player_HangStruggle"));
	StruggleAnimation = Struggle.Object;
}

void AWellGhost::InitWell(AWellWinchActor* InWinch, const FVector& InWellOrigin)
{
	Winch = InWinch;
	WellOrigin = InWellOrigin;
}

void AWellGhost::BeginPlay()
{
	Super::BeginPlay();

	// 흰 기본 재질에 창백한 색을 입힙니다
	for (UStaticMeshComponent* Part : { Body.Get(), Head.Get() })
	{
		if (UMaterialInstanceDynamic* Pale = Part->CreateDynamicMaterialInstance(0))
			Pale->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.75f, 0.8f, 0.85f));
	}
	// 빨간 불은 우물 속에 둡니다
	WellLight->SetWorldLocation(FVector(WellOrigin) + FVector(0.0f, 0.0f, -150.0f));

	if (HasAuthority())
	{
		RevealStartTime = GetServerTime();
		PhaseStartTime = GetWorld()->GetTimeSeconds();
		MoveGhostTo(FVector(WellOrigin) + FVector(0.0f, 0.0f, AppearHeight), FRotator(0.0f, GetActorRotation().Yaw, 0.0f));
		UE_LOG(LogDimhallow, Log, TEXT("[WellGhost] %s reveal starts"), *GetName());
	}
	OnRep_Phase();
}

void AWellGhost::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	RestoreLights();
	ClearVictimScreen();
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
	DOREPLIFETIME(AWellGhost, HangStartTime);
	DOREPLIFETIME(AWellGhost, Winch);
	DOREPLIFETIME(AWellGhost, WellOrigin);
}

void AWellGhost::OnRep_Phase()
{
	// 드러나기 전에는 몸도 빨간 불도 보이지 않습니다
	SetActorHiddenInGame(Phase == EWellGhostPhase::Reveal || Phase == EWellGhostPhase::Hang);
	if (Phase != EWellGhostPhase::Reveal) RestoreLights();
}

float AWellGhost::GetServerTime() const
{
	const AGameStateBase* State = GetWorld()->GetGameState();
	return State ? State->GetServerWorldTimeSeconds() : GetWorld()->GetTimeSeconds();
}

FVector AWellGhost::GetNeckLocation() const
{
	return GetActorTransform().TransformPosition(FVector(0.0f, 0.0f, 62.0f));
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

	TickVictim();
}

void AWellGhost::TickReveal()
{
	const float Time = GetServerTime() - RevealStartTime;

	if (!bLaughed)
	{
		bLaughed = true;
		if (LaughSound && Time < 1.5f && GetNetMode() != NM_DedicatedServer)
			UGameplayStatics::PlaySoundAtLocation(this, LaughSound, FVector(WellOrigin) + FVector(0.0f, 0.0f, 100.0f), 1.0f, LaughPitch);
	}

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
		if (ULocalLightComponent* Light = Entry.Key.Get()) Light->SetIntensity(Entry.Value * Level);
	}

	// 암전: 근처에 있는 내 화면도 까맣게 합니다
	if (Time >= FlickerDuration && !bScreenDark)
	{
		bScreenDark = true;
		for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
		{
			APlayerController* PC = It->Get();
			if (PC && PC->IsLocalController() && PC->PlayerCameraManager && PC->GetPawn()
				&& FVector::Dist(PC->GetPawn()->GetActorLocation(), WellOrigin) <= FlickerRadius)
			{
				PC->PlayerCameraManager->StartCameraFade(0.0f, 1.0f, 0.08f, FLinearColor::Black, false, true);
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
		if (ULocalLightComponent* Light = Entry.Key.Get()) Light->SetIntensity(Entry.Value);
	}
	FlickerLights.Reset();
	if (bScreenDark && GetWorld())
	{
		for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
		{
			APlayerController* PC = It->Get();
			if (PC && PC->IsLocalController() && PC->PlayerCameraManager)
				PC->PlayerCameraManager->StartCameraFade(1.0f, 0.0f, 0.15f, FLinearColor::Black, false, false);
		}
	}
}

void AWellGhost::SetPhase(EWellGhostPhase NewPhase)
{
	Phase = NewPhase;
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

	case EWellGhostPhase::Appear:
		if (Elapsed >= AppearDuration) SetPhase(EWellGhostPhase::Hunt);
		break;

	case EWellGhostPhase::Hunt:
		TickHunt(DeltaSeconds);
		break;

	case EWellGhostPhase::Grab:
		if (!IsValid(Victim)) { FinishCatch(); break; }
		// 잡힌 사람 눈앞에 얼굴을 바짝 들이밉니다
		MoveGhostTo(GrabSpot, FRotator(0.0f, (Victim->GetActorLocation() - GrabSpot).GetSafeNormal2D().Rotation().Yaw, 0.0f));
		if (Elapsed >= GrabDuration) SetPhase(EWellGhostPhase::Dive);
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

void AWellGhost::TickHunt(float DeltaSeconds)
{
	const float Now = GetWorld()->GetTimeSeconds();

	// 쫓을 사람: 우물 가까이 있는 사람 중 귀신에게 가장 가까운 사람
	Target = nullptr;
	float Best = TNumericLimits<float>::Max();
	for (TActorIterator<ADimhallowCharacter> It(GetWorld()); It; ++It)
	{
		if (It->IsOutOfPlay() || FVector::Dist2D(It->GetActorLocation(), WellOrigin) > LeaveRadius) continue;
		const float Distance = FVector::Dist(It->GetActorLocation(), GetActorLocation());
		if (Distance < Best) { Best = Distance; Target = *It; }
	}

	// 아무도 가까이 없는 채로 오래 지나면 우물로 돌아갑니다
	LonelyTime = Target ? 0.0f : LonelyTime + DeltaSeconds;
	if (LonelyTime >= LeaveTime)
	{
		SetPhase(EWellGhostPhase::Return);
		return;
	}
	if (!Target || Now < ChokeEndTime) return;

	const FVector Goal = Target->GetActorLocation() + FVector(0.0f, 0.0f, ChaseHeight);
	FVector Next = FMath::VInterpConstantTo(GetActorLocation(), Goal, DeltaSeconds, FlySpeed);
	const float Yaw = (Goal - GetActorLocation()).GetSafeNormal2D().Rotation().Yaw;

	// 목에 걸린 줄은 도르래에서 LeashLength까지만 늘어납니다
	const FVector Anchor = GetLeashAnchor();
	const FVector NeckOffset = GetNeckLocation() - GetActorLocation();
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
		}
	}
	MoveGhostTo(Next, FRotator(0.0f, Yaw, 0.0f));

	if (FVector::Dist(GetActorLocation(), Goal) <= CatchRadius) Catch(Target);
}

void AWellGhost::Catch(ADimhallowCharacter* Caught)
{
	if (!IsValid(Caught) || Caught->IsOutOfPlay()) return;
	Victim = Caught;
	// 조작을 잠그고 시선을 귀신에게 돌립니다(다른 괴물 처형과 같은 방식)
	Victim->BeginExecutionOnServer(this);
	const FVector Eyes = Victim->GetPawnViewLocation();
	const FVector Facing = Victim->GetActorForwardVector().GetSafeNormal2D();
	GrabSpot = Eyes + Facing * GrabFaceDistance - FVector(0.0f, 0.0f, FaceHeight);
	MulticastJumpscare();
	UE_LOG(LogDimhallow, Warning, TEXT("[WellGhost] %s caught %s"), *GetName(), *GetNameSafe(Victim));
	SetPhase(EWellGhostPhase::Grab);
}

void AWellGhost::TickDive(float DeltaSeconds)
{
	if (!IsValid(Victim)) { FinishCatch(); return; }

	// 우물 위로 넘어간 뒤 곧장 아래로, 사람이 매달릴 깊이까지 머리부터 내려갑니다
	const FVector Above = FVector(WellOrigin) + FVector(0.0f, 0.0f, DiveRise);
	const float HangCentreZ = GetLeashAnchor().Z - HangRopeLength - HangHeadOffset;
	const FVector Bottom(WellOrigin.X, WellOrigin.Y, HangCentreZ - VictimTrail);
	const FVector Goal = bSinking ? Bottom : Above;
	const FVector Next = FMath::VInterpConstantTo(GetActorLocation(), Goal, DeltaSeconds, DiveSpeed);
	const FVector Heading = (Goal - GetActorLocation()).GetSafeNormal();
	// 머리(+Z)가 나아가는 쪽을 향하므로 내려갈 때는 거꾸로 뒤집힙니다
	const FRotator Turned = Heading.IsNearlyZero() ? GetActorRotation() : FRotationMatrix::MakeFromZX(Heading, GetActorForwardVector()).Rotator();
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

	// 끌려 내려가는 동안과 매달린 동안 몸이 버둥거립니다(모든 컴퓨터에서 각자).
	// 다른 코드가 애니메이션을 다시 초기화하면 재생이 비므로, 비어 있으면 매 틱 다시 겁니다
	if (StruggleAnimation && (Phase == EWellGhostPhase::Dive || Phase == EWellGhostPhase::Hang))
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
			if (VictimBody->GetAnimationMode() != EAnimationMode::AnimationSingleNode || !Single || Single->GetAnimationAsset() != StruggleAnimation)
				VictimBody->PlayAnimation(StruggleAnimation, true);
		}
	}

	if (Phase == EWellGhostPhase::Dive)
	{
		// 머리를 귀신이 붙든 채 몸이 뒤로 따라옵니다(모든 컴퓨터에서 같은 계산)
		Victim->SetActorLocationAndRotation(GetActorLocation() - GetActorUpVector() * VictimTrail, GetActorRotation(),
			false, nullptr, ETeleportType::TeleportPhysics);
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

void AWellGhost::StopVictimStruggle()
{
	if (!bVictimStruggling) return;
	bVictimStruggling = false;
	if (IsValid(Victim))
		if (USkeletalMeshComponent* VictimBody = Victim->GetMesh()) VictimBody->VisibilityBasedAnimTickOption = VictimTickOption;
	// 쓰러지면 기어가는 모션, 죽으면 래그돌이 몸을 맡으므로 그때는 건드리지 않습니다
	if (IsValid(Victim) && !Victim->IsDowned() && !Victim->IsDead())
		if (USkeletalMeshComponent* VictimBody = Victim->GetMesh()) VictimBody->SetAnimationMode(EAnimationMode::AnimationBlueprint);
}

void AWellGhost::ClearVictimScreen()
{
	HangVignette->bEnabled = false;
	if (!bVictimDark || !IsValid(Victim)) return;
	bVictimDark = false;
	if (APlayerController* Viewer = Victim->GetFirstPersonViewer())
		if (Viewer->PlayerCameraManager) Viewer->PlayerCameraManager->StopCameraFade();
}

void AWellGhost::MulticastJumpscare_Implementation()
{
	if (JumpscareSound && GetNetMode() != NM_DedicatedServer)
		UGameplayStatics::PlaySoundAtLocation(this, JumpscareSound, GetActorLocation());
}

void AWellGhost::MulticastChoke_Implementation()
{
	UE_LOG(LogDimhallow, Log, TEXT("[WellGhost] %s chokes on the rope"), *GetName());
	if (ChokeSound && GetNetMode() != NM_DedicatedServer)
		UGameplayStatics::PlaySoundAtLocation(this, ChokeSound, GetNeckLocation(), 1.0f, ChokePitch);
}
