// Copyright Epic Games, Inc. All Rights Reserved.

#include "MapGen/StartLiftActor.h"
#include "Dimhallow.h"
#include "Match/RoundState.h"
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

float AStartLiftActor::GetLiftHeight(double ServerNow) const
{
	if (RiseStartTime < 0.0) return 0.0f;
	// 덜컹거리며 출발해서 위에서 천천히 멈춥니다.
	const float Rise = FMath::Clamp(static_cast<float>(ServerNow - RiseStartTime) / RiseTime, 0.0f, 1.0f);
	const float Height = LiftTravel * (FMath::SmoothStep(0.0f, 1.0f, Rise) + FMath::Sin(Rise * PI * 6.0f) * 0.02f * (1.0f - Rise));
	return FMath::Clamp(Height, 0.0f, LiftTravel);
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
	// 다 올라가고 화면도 밝아졌으면 더 할 일이 없습니다.
	if (bFadedIn && GameState && RiseStartTime >= 0.0 && GameState->GetServerWorldTimeSeconds() > RiseStartTime + RiseTime + 0.5)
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
}
