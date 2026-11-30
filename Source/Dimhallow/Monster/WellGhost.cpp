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
	Mesh->SetAnimationMode(EAnimationMode::AnimationSingleNode);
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

	// 빨간 불은 우물 속에 둡니다
	WellLight->SetWorldLocation(FVector(WellOrigin) + FVector(0.0f, 0.0f, -150.0f));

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
	RestoreChaseLights();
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
	// 드러나기 전에는 몸도 빨간 불도 보이지 않습니다. 깜빡임 끝무렵 우물 속에서 솟아오르는 몸만 먼저 보이고, 빨간 불은 다 올라온 뒤 암전이 끝날 때 켜집니다
	SetActorHiddenInGame((Phase == EWellGhostPhase::Reveal && !bEmerging) || Phase == EWellGhostPhase::Hang);
	WellLight->SetVisibility(Phase != EWellGhostPhase::Reveal);
	if (Phase != EWellGhostPhase::Reveal) RestoreLights();
	if (Phase == EWellGhostPhase::Appear) AppearLocalStart = GetWorld()->GetTimeSeconds();
	UpdateGhostAnimation();
}

float AWellGhost::GetRiseTime() const
{
	return RiseAnimation ? RiseAnimation->GetPlayLength() : 0.0f;
}

void AWellGhost::UpdateGhostAnimation()
{
	// 출현은 앞으로 접힌 자세에서 허리를 펴고 잠깐 가만히 떠 있다가, 추격은 달려드는 동작, 잡은 뒤로는 잡은 자세 그대로 다이빙합니다. 복귀는 접힌 자세
	UAnimSequenceBase* Wanted = AppearAnimation;
	bool bLoop = true;
	if (Phase == EWellGhostPhase::Appear)
	{
		const float Since = GetWorld()->GetTimeSeconds() - AppearLocalStart;
		if (Since >= AppearDuration + GetRiseTime() && IdleAnimation) Wanted = IdleAnimation;
		else if (Since >= AppearDuration && RiseAnimation) { Wanted = RiseAnimation; bLoop = false; }
	}
	else if (Phase == EWellGhostPhase::Hunt) Wanted = ChaseAnimation;
	else if (Phase == EWellGhostPhase::Grab || Phase == EWellGhostPhase::Dive || Phase == EWellGhostPhase::Hang) Wanted = GrabAnimation;
	if (!Wanted || !Mesh) return;
	const UAnimSingleNodeInstance* Single = Mesh->GetSingleNodeInstance();
	if (Wanted == PlayingAnimation && Single && Single->GetAnimationAsset() == Wanted) return;
	PlayingAnimation = Wanted;
	Mesh->PlayAnimation(Wanted, bLoop);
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
	// 귀신 얼굴을 보되, 귀신 머리 위쪽이 화면 위쪽이 되게 화면을 돌립니다
	static const FName HeadBone(TEXT("Head"));
	const FVector Face = Mesh && Mesh->GetBoneIndex(HeadBone) != INDEX_NONE ? Mesh->GetBoneLocation(HeadBone) : GetActorLocation();
	return FRotationMatrix::MakeFromXZ(Face - Eyes, GetActorUpVector()).Rotator();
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

	if (Phase == EWellGhostPhase::Appear) UpdateGhostAnimation();
	TickVictim();
	TickChaseFlicker();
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
			ChaseLights.RemoveAtSwap(Index);
			continue;
		}
		const float Closeness = 1.0f - Distance / FMath::Max(ChaseFlickerRadius, 1.0f);
		const uint32 Seed = HashCombine(GetTypeHash(Light), GetTypeHash(Step));
		const float Noise = FMath::Frac(FMath::Sin(static_cast<float>(Seed % 100000u) * 12.9898f + 4.1f) * 43758.5453f);
		const float Level = Noise < FMath::Lerp(ChaseFlickerChanceFar, ChaseFlickerChanceNear, Closeness) ? FlickerLow : 1.0f;
		Entry.Applied = Entry.Base * Level;
		Light->SetIntensity(Entry.Applied);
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
	}
	ChaseLights.Reset();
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
		if (!HasAuthority()) SetActorLocation(ServerLocation);
		SetActorHiddenInGame(false);
	}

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
		MoveGhostTo(GetEmergeLocation(GetServerTime() - RevealStartTime), FRotator(0.0f, GetActorRotation().Yaw, 0.0f));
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
		if (Elapsed >= AppearDuration + GetRiseTime() + IdleHoldTime) SetPhase(EWellGhostPhase::Hunt);
		break;

	case EWellGhostPhase::Hunt:
		TickHunt(DeltaSeconds);
		break;

	case EWellGhostPhase::Grab:
		if (!IsValid(Victim)) { FinishCatch(); break; }
		// 잡은 자리에 떠서 붙든 사람을 마주 봅니다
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
	// 귀신은 그 자리에 멈추고, 사람이 귀신 손으로 끌려옵니다(TickVictim)
	GrabSpot = GetActorLocation();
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
		HoldFrom = Victim->GetActorTransform();
	}

	// 귀신을 마주 보고 뒤로 젖힌 자세. 귀신이 뒤집혀 다이빙하면 같이 뒤집힙니다
	const FQuat WantRotation = GetActorQuat() * FRotator(GrabLeanBack, 180.0f, 0.0f).Quaternion();
	Victim->SetActorRotation(WantRotation, ETeleportType::TeleportPhysics);
	// 귀신 손바닥에 위팔이 오도록 몸을 옮깁니다(애니메이션으로 몸이 움직여도 매 틱 다시 맞춥니다)
	const FVector Palms = (Mesh->GetBoneLocation(LeftHand) + Mesh->GetBoneLocation(RightHand)) * 0.5f + GetActorForwardVector() * PalmReach;
	const FVector Grip = (VictimBody->GetBoneLocation(LeftArm) + VictimBody->GetBoneLocation(RightArm)) * 0.5f - Victim->GetActorUpVector() * GripDrop;
	const FVector WantLocation = Victim->GetActorLocation() + (Palms - Grip);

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
