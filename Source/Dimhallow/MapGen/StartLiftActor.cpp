// Copyright Epic Games, Inc. All Rights Reserved.

#include "MapGen/StartLiftActor.h"
#include "Dimhallow.h"
#include "Match/RoundState.h"
#include "MapGen/GroundCutSubsystem.h"
#include "Engine/OverlapResult.h"
#include "GameFramework/Pawn.h"
#include "TimerManager.h"
#include "Multiplayer/LoadingScreenSubsystem.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/Level.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "Camera/PlayerCameraManager.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"
#include "Sound/SoundBase.h"

AStartLiftActor::AStartLiftActor()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	bAlwaysRelevant = true;

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	LiftButton = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("LiftButton"));
	LiftButton->SetupAttachment(RootComponent);
	LiftButton->SetUsingAbsoluteLocation(true);
	LiftButton->SetUsingAbsoluteRotation(true);
	LiftButton->SetUsingAbsoluteScale(true);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> ButtonMesh(TEXT("/Game/MapGen/Modules/Exit/Meshes/SM_Exit_LiftButton.SM_Exit_LiftButton"));
	if (ButtonMesh.Succeeded()) LiftButton->SetStaticMesh(ButtonMesh.Object);
	// 시작 리프트의 버튼은 모양만 있습니다. 상호작용 선에도 걸리지 않아 누를 수 없습니다.
	LiftButton->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	LiftButton->SetVisibility(false);
	static ConstructorHelpers::FObjectFinder<USoundBase> DefaultLiftMove(TEXT("/Game/Audio/Interaction/Lift_Move.Lift_Move"));
	if (DefaultLiftMove.Succeeded()) LiftMoveSound = DefaultLiftMove.Object;
	static ConstructorHelpers::FObjectFinder<USoundBase> DefaultLiftArrive(TEXT("/Game/Audio/Interaction/Lift_Arrive.Lift_Arrive"));
	if (DefaultLiftArrive.Succeeded()) LiftArriveSound = DefaultLiftArrive.Object;
}

void AStartLiftActor::BeginPlay()
{
	Super::BeginPlay();
	FindLift();
	UpdateLift();
	UpdateFade();

	// 쉘터의 시작 리프트는 맵 지형보다 아래에서 출발합니다. 지형은 그리기만 파내져 있고(안전지대) 충돌은 남아 있으므로,
	// 리프트 위 기둥에 있는 사람은 땅 전부를 무시하고 올라오게 합니다. 캐릭터 움직임은 서버와 조종하는 컴퓨터가 같이 계산하므로 양쪽에서 검사합니다.
	if (const UGroundCutSubsystem* Ground = UGroundCutSubsystem::Get(this))
		for (AActor* Actor : Ground->GetGroundActors()) Terrain.Add(Actor);
	if (LiftActor && Terrain.Num() > 0)
		GetWorldTimerManager().SetTimer(ShaftTimer, this, &AStartLiftActor::UpdateShaftRiders, ShaftCheckInterval, true);
}

void AStartLiftActor::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(ShaftTimer);
	for (const TWeakObjectPtr<UPrimitiveComponent>& Body : ShaftRiders) SetIgnoreTerrain(Body.Get(), false);
	ShaftRiders.Reset();
	Super::EndPlay(EndPlayReason);
}

void AStartLiftActor::UpdateShaftRiders()
{
	// 내려간 리프트 아래 1m부터 다 올라간 리프트 위 2m까지의 기둥에 몸이 걸친 캐릭터는 땅을 통과하고, 빠져나가면 다시 땅을 밟습니다.
	const FVector Base = LiftStart.GetLocation();
	const float Bottom = -100.0f;
	const float Top = LiftTravel + 200.0f;
	const FVector Centre = Base + FVector(0.0f, 0.0f, (Top + Bottom) * 0.5f);
	const FCollisionShape Column = FCollisionShape::MakeBox(FVector(ShaftHalfWidth, ShaftHalfWidth, (Top - Bottom) * 0.5f));
	FCollisionQueryParams Params(SCENE_QUERY_STAT(StartLiftShaft), false, this);
	TArray<FOverlapResult> Overlaps;
	GetWorld()->OverlapMultiByObjectType(Overlaps, Centre, LiftStart.GetRotation(), FCollisionObjectQueryParams(ECC_Pawn), Column, Params);

	TSet<TWeakObjectPtr<UPrimitiveComponent>> Inside;
	for (const FOverlapResult& Overlap : Overlaps)
	{
		UPrimitiveComponent* Body = Overlap.GetComponent();
		if (Body && Cast<APawn>(Body->GetOwner()) && Body == Body->GetOwner()->GetRootComponent()) Inside.Add(Body);
	}
	for (const TWeakObjectPtr<UPrimitiveComponent>& Body : Inside)
		if (!ShaftRiders.Contains(Body)) SetIgnoreTerrain(Body.Get(), true);
	for (const TWeakObjectPtr<UPrimitiveComponent>& Body : ShaftRiders)
		if (!Inside.Contains(Body)) SetIgnoreTerrain(Body.Get(), false);
	ShaftRiders = MoveTemp(Inside);
}

void AStartLiftActor::SetIgnoreTerrain(UPrimitiveComponent* Body, bool bIgnore) const
{
	// 캐릭터는 캡슐로 움직이므로 캡슐에만 겁니다. 리프트와 쉘터는 그대로 밟히고, 땅만 없는 것처럼 지나갑니다.
	if (!Body || Body != (Body->GetOwner() ? Body->GetOwner()->GetRootComponent() : nullptr) || !Cast<APawn>(Body->GetOwner())) return;
	for (const TWeakObjectPtr<AActor>& Ground : Terrain)
		if (Ground.IsValid()) Body->IgnoreActorWhenMoving(Ground.Get(), bIgnore);
}

void AStartLiftActor::FindLift()
{
	// 같은 모듈 안의 리프트를 찾아 움직일 수 있게 합니다. 서버에서도 움직여야 몸이 리프트를 따라 올라갑니다.
	if (const ULevel* Level = GetLevel())
		for (AActor* Actor : Level->Actors)
			if (AStaticMeshActor* Mesh = Cast<AStaticMeshActor>(Actor))
			{
				const UStaticMesh* Asset = Mesh->GetStaticMeshComponent()->GetStaticMesh();
				if (Asset && Asset->GetName() == TEXT("SM_Exit_LiftPlatform"))
				{
					LiftActor = Mesh;
					LiftStart = Mesh->GetActorTransform();
					break;
				}
			}
	if (!LiftActor)
	{
		UE_LOG(LogDimhallow, Warning, TEXT("[Start] No lift platform in %s"), *GetNameSafe(GetLevel()));
		return;
	}
	LiftActor->GetRootComponent()->SetMobility(EComponentMobility::Movable);
	LiftButton->SetVisibility(true);
}

float AStartLiftActor::RiseCurve(float Rise)
{
	// 덜컹거리며 출발해서 위에서 천천히 멈춥니다.
	Rise = FMath::Clamp(Rise, 0.0f, 1.0f);
	return FMath::Clamp(FMath::SmoothStep(0.0f, 1.0f, Rise) + FMath::Sin(Rise * PI * 6.0f) * 0.02f * (1.0f - Rise), 0.0f, 1.0f);
}

float AStartLiftActor::GetLiftHeight(double ServerNow) const
{
	if (RiseStartTime < 0.0) return 0.0f;
	// 보충 요청으로 불리면 갱도 바닥까지 내려갔다가, 잠시 멈춘 뒤 사람을 태우고 다시 올라옵니다.
	if (CallStartTime >= 0.0 && ServerNow >= CallStartTime)
	{
		const float Elapsed = static_cast<float>(ServerNow - CallStartTime);
		if (Elapsed < CallDownTime) return LiftTravel * (1.0f - FMath::SmoothStep(0.0f, 1.0f, Elapsed / CallDownTime));
		if (Elapsed < CallDownTime + CallWaitTime) return 0.0f;
		return LiftTravel * RiseCurve((Elapsed - CallDownTime - CallWaitTime) / CallRiseTime);
	}
	return LiftTravel * RiseCurve(static_cast<float>(ServerNow - RiseStartTime) / RiseTime);
}

bool AStartLiftActor::IsReadyForCall(double ServerNow) const
{
	if (!LiftActor || RiseStartTime < 0.0 || ServerNow < RiseStartTime + RiseTime) return false;
	return CallStartTime < 0.0 || ServerNow >= CallStartTime + GetCallTime();
}

bool AStartLiftActor::CallOnServer()
{
	const AGameStateBase* GameState = GetWorld()->GetGameState();
	if (!HasAuthority() || !GameState) return false;
	const double Now = GameState->GetServerWorldTimeSeconds();
	if (!IsReadyForCall(Now)) return false;
	CallStartTime = Now;
	OnRep_CallStartTime();
	ForceNetUpdate();
	UE_LOG(LogDimhallow, Log, TEXT("[Start][Server] Lift called down for %.1f s"), GetCallTime());
	return true;
}

void AStartLiftActor::OnRep_CallStartTime()
{
	CallDownSound.Reset();
	CallUpSound.Reset();
	SetActorTickEnabled(true);
}

void AStartLiftActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	SecondsAlive += DeltaSeconds;
	const AGameStateBase* GameState = GetWorld()->GetGameState();
	if (HasAuthority() && RiseStartTime < 0.0 && GameState)
	{
		// 모두 로딩을 마치면(로딩 화면이 걷히면) 잠시 뒤 올라가기 시작합니다.
		// 로딩 화면 없이 바로 시작한 경우(에디터 Play)에는 모두의 로딩 완료 신호가 오지 않으므로 조금 뒤 그냥 올라갑니다.
		const ULoadingScreenSubsystem* Loading = GetGameInstance() ? GetGameInstance()->GetSubsystem<ULoadingScreenSubsystem>() : nullptr;
		if (Loading && Loading->IsShowing()) bSawLoading = true;
		const bool bWaitForPlayers = ARoundState::Find(GetWorld()) != nullptr && bSawLoading;
		if (bWaitForPlayers ? ARoundState::AreAllPlayersLoaded(GetWorld()) : SecondsAlive >= FallbackStartDelay)
		{
			RiseStartTime = GameState->GetServerWorldTimeSeconds() + RiseDelay;
			ForceNetUpdate();
			UE_LOG(LogDimhallow, Log, TEXT("[Start][Server] Lift rises in %.1f s"), RiseDelay);
		}
	}
	UpdateLift();
	UpdateFade();
	// 다 올라가고 화면도 밝아졌으면 더 할 일이 없습니다. 보충 요청으로 불려 다녀오는 중이면 끝날 때까지 움직입니다.
	const double TickNow = GameState ? GameState->GetServerWorldTimeSeconds() : 0.0;
	const bool bCallOver = CallStartTime < 0.0 || TickNow > CallStartTime + GetCallTime() + 0.5;
	if (bFadedIn && GameState && RiseStartTime >= 0.0 && TickNow > RiseStartTime + RiseTime + 0.5 && bCallOver)
	{
		UpdateLift();
		SetActorTickEnabled(false);
	}
}

void AStartLiftActor::UpdateLift()
{
	if (!LiftActor) return;
	const AGameStateBase* GameState = GetWorld()->GetGameState();
	const double Now = GameState ? GameState->GetServerWorldTimeSeconds() : GetWorld()->GetTimeSeconds();
	LiftActor->SetActorLocation(LiftStart.GetLocation() + FVector(0, 0, GetLiftHeight(Now)));
	// 탈출 리프트와 같은 자리(기둥 상자 앞)에 버튼을 붙여 둡니다.
	const FTransform Lift = LiftActor->GetActorTransform();
	LiftButton->SetWorldLocationAndRotation(Lift.TransformPosition(FVector(-176.0f, 0.0f, 110.0f)), Lift.GetRotation());
	// 올라가는 동안 모터가 돌고, 다 올라가는 순간 멈추며 잠기는 소리가 납니다. 각 컴퓨터가 같은 시각표로 틉니다
	if (RiseStartTime >= 0.0 && GetNetMode() != NM_DedicatedServer)
	{
		FLiftRideSound::FSettings Settings;
		Settings.Move = LiftMoveSound;
		Settings.Arrive = LiftArriveSound;
		Settings.ArriveLead = LiftArriveLead;
		Settings.Radius = LiftSoundRadius;
		Settings.Volume = LiftSoundVolume;
		RiseSound.Update(this, LiftActor->GetRootComponent(), static_cast<float>(Now - RiseStartTime), RiseTime, Settings);
		// 불려 갈 때는 내려가며 바닥에서 멈추는 소리, 올라오며 위에서 잠기는 소리를 차례로 냅니다
		if (CallStartTime >= 0.0)
		{
			const float Elapsed = static_cast<float>(Now - CallStartTime);
			CallDownSound.Update(this, LiftActor->GetRootComponent(), Elapsed, CallDownTime, Settings);
			CallUpSound.Update(this, LiftActor->GetRootComponent(), Elapsed - CallDownTime - CallWaitTime, CallRiseTime, Settings);
		}
	}
}

void AStartLiftActor::UpdateFade()
{
	if (bFadedIn || GetNetMode() == NM_DedicatedServer) return;
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!PC || !PC->IsLocalController() || !PC->PlayerCameraManager) return;
	const ULoadingScreenSubsystem* Loading = GetGameInstance() ? GetGameInstance()->GetSubsystem<ULoadingScreenSubsystem>() : nullptr;
	if (Loading && Loading->IsShowing())
	{
		// 로딩 화면 뒤에서는 화면을 까맣게 잡아 두어, 로딩이 걷히는 순간 검은 화면에서 시작하게 합니다.
		PC->PlayerCameraManager->SetManualCameraFade(1.0f, FLinearColor::Black, false);
		return;
	}
	PC->PlayerCameraManager->StartCameraFade(1.0f, 0.0f, FadeInTime, FLinearColor::Black, false, false);
	bFadedIn = true;
	// 화면이 밝아지는 순간 리프트 출구(리프트의 열린 쪽, +X)를 보게 합니다. 늦게 들어온 클라이언트는 서버가 보낸 시작 방향이
	// 폰을 받기 전에 도착해 덮어써지기도 해서, 각 컴퓨터가 직접 맞춥니다. 리프트 위에 있을 때만 돌립니다.
	const APawn* Pawn = PC->GetPawn();
	if (LiftActor && Pawn && FVector::Dist2D(Pawn->GetActorLocation(), LiftActor->GetActorLocation()) < 300.0f)
	{
		PC->SetControlRotation(FRotator(0.0f, LiftActor->GetActorRotation().Yaw, 0.0f));
	}
}

void AStartLiftActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AStartLiftActor, RiseStartTime);
	DOREPLIFETIME(AStartLiftActor, CallStartTime);
}
