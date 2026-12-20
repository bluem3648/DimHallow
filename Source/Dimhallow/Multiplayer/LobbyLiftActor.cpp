// Copyright Epic Games, Inc. All Rights Reserved.

#include "Multiplayer/LobbyLiftActor.h"
#include "Dimhallow.h"
#include "DimhallowCharacter.h"
#include "Multiplayer/MultiplayerSessionSubsystem.h"
#include "Multiplayer/LobbyMapMonitor.h"
#include "Interaction/LiftButtonPost.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/Level.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "Net/UnrealNetwork.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

ALobbyLiftActor::ALobbyLiftActor()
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
	// 상호작용 선(Visibility)에만 걸리는 버튼입니다.
	LiftButton->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	LiftButton->SetCollisionResponseToAllChannels(ECR_Ignore);
	LiftButton->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	LiftButton->SetVisibility(false);
	// 버튼은 리프트에 붙지 않고, 행선지 모니터와 리프트 사이 바닥에 선 기둥에 있습니다
	ButtonPost = LiftButtonPost::Create(this, RootComponent);
	Cage.Create(this, RootComponent);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> RailedLiftMesh(TEXT("/Game/MapGen/Modules/Shelter/Meshes/SM_Shelter_StartLift.SM_Shelter_StartLift"));
	if (RailedLiftMesh.Succeeded()) RailedLiftPlatform = RailedLiftMesh.Object;
	static ConstructorHelpers::FObjectFinder<USoundBase> DefaultLiftMove(TEXT("/Game/Audio/Interaction/Lift_Move.Lift_Move"));
	if (DefaultLiftMove.Succeeded()) LiftMoveSound = DefaultLiftMove.Object;
	MapMonitorClass = ALobbyMapMonitor::StaticClass();
}

void ALobbyLiftActor::BeginPlay()
{
	Super::BeginPlay();
	FindLift();
	UpdateLift();
	// 행선지 모니터는 리프트 버튼 기둥 너머에 둡니다. 상태는 방 금고에 있어서 각 컴퓨터가 자기 것을 세웁니다
	if (LiftActor && MapMonitorClass && GetNetMode() != NM_DedicatedServer)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		const FTransform At(LiftStart.GetRotation() * FRotator(0.0f, MapMonitorYaw, 0.0f).Quaternion(), LiftStart.TransformPosition(MapMonitorOffset));
		MapMonitor = GetWorld()->SpawnActor<ALobbyMapMonitor>(MapMonitorClass, At, Params);
		if (MapMonitor) MapMonitor->Setup(this);
	}
}

void ALobbyLiftActor::FindLift()
{
	// 로비 레벨의 리프트를 찾습니다. 서버에서도 움직여야 몸이 리프트를 따라 올라갑니다.
	for (TActorIterator<AStaticMeshActor> It(GetWorld()); It; ++It)
	{
		const UStaticMesh* Asset = It->GetStaticMeshComponent()->GetStaticMesh();
		if (Asset && Asset->GetName() == TEXT("SM_Lobby_LiftPlatform")) { LiftActor = *It; LiftStart = It->GetActorTransform(); break; }
	}
	if (!LiftActor)
	{
		UE_LOG(LogDimhallow, Warning, TEXT("[Lobby] No lift platform in the lobby"));
		return;
	}
	LiftActor->GetRootComponent()->SetMobility(EComponentMobility::Movable);
	// 쉘터 리프트와 똑같이, 사방에 난간이 있고 앞(+X)만 뚫린 모델(크기·재질 같음)로 바꿉니다
	if (RailedLiftPlatform) LiftActor->GetStaticMeshComponent()->SetStaticMesh(RailedLiftPlatform);
	PlaceButtonPost();
}

void ALobbyLiftActor::PlaceButtonPost()
{
	if (!LiftActor) return;
	const FTransform Stand = LiftButtonPost::FindStand(GetWorld(), LiftStart, ButtonPostOffset, ButtonPostYaw, TArray<const AActor*>{ this, LiftActor.Get() });
	ButtonPost->SetWorldTransform(Stand);
	ButtonPost->SetVisibility(true);
	LiftButton->SetWorldLocationAndRotation(Stand.TransformPosition(LiftButtonPost::ButtonAt), Stand.GetRotation());
	LiftButton->SetVisibility(true);
}

double ALobbyLiftActor::GetServerTime() const
{
	const AGameStateBase* State = GetWorld() ? GetWorld()->GetGameState() : nullptr;
	return State ? State->GetServerWorldTimeSeconds() : (GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0);
}

float ALobbyLiftActor::GetLiftHeight(double Now) const
{
	if (DepartTime < 0.0) return 0.0f;
	// 덜컹거리며 출발해서 천천히 올라갑니다.
	const float Rise = FMath::Clamp(static_cast<float>(Now - DepartTime) / RiseTime, 0.0f, 1.0f);
	const float Height = LiftTravel * (FMath::SmoothStep(0.0f, 1.0f, Rise) + FMath::Sin(Rise * PI * 6.0f) * 0.02f * (1.0f - Rise));
	return FMath::Clamp(Height, 0.0f, LiftTravel);
}

bool ALobbyLiftActor::IsOnLift(const ADimhallowCharacter* Character) const
{
	if (!LiftActor || !IsValid(Character)) return false;
	// 리프트 바닥(가로세로 3.96m) 안, 바닥 위 2.5m 안에 서 있으면 탄 것입니다.
	const FVector Local = LiftActor->GetActorTransform().InverseTransformPosition(Character->GetActorLocation());
	return FMath::Abs(Local.X) < 190.0f && FMath::Abs(Local.Y) < 190.0f && Local.Z > -20.0f && Local.Z < 250.0f;
}

void ALobbyLiftActor::CountRiders(int32& OutAboard, int32& OutPlayers) const
{
	OutAboard = OutPlayers = 0;
	for (TActorIterator<ADimhallowCharacter> It(GetWorld()); It; ++It)
	{
		if (!It->CanPlay() || It->IsActorBeingDestroyed()) continue;
		++OutPlayers;
		if (IsOnLift(*It)) ++OutAboard;
	}
}

bool ALobbyLiftActor::CanDepartOnServer() const
{
	const UGameInstance* GameInstance = GetGameInstance();
	const UMultiplayerSessionSubsystem* Sessions = GameInstance ? GameInstance->GetSubsystem<UMultiplayerSessionSubsystem>() : nullptr;
	if (!Sessions) return false;
	// 방장이 방을 연 로비에서만 게임을 시작합니다. 에디터 Play처럼 방이 없으면 리프트만 타 보고 돌아옵니다.
	return Sessions->CanStartGame() || (GetWorld()->IsPlayInEditor() && !Sessions->IsInRoom());
}

bool ALobbyLiftActor::TryDepart(ADimhallowCharacter* Character)
{
	if (!HasAuthority() || !LiftActor || DepartTime >= 0.0 || !IsValid(Character) || !Character->CanPlay()) return false;
	if (!IsOnLift(Character)) return false;
	const APlayerController* PC = Cast<APlayerController>(Character->GetController());
	if (!PC || PC->GetPawn() != Character || PC->IsLookInputIgnored()) return false;
	// 클라이언트가 보낸 좌표 대신 서버의 눈 위치에서 버튼까지 선을 그어 확인합니다.
	const FVector Eye = Character->GetPawnViewLocation();
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(LobbyLiftButton), false, Character);
	if (!GetWorld()->LineTraceSingleByChannel(Hit, Eye, LiftButton->GetComponentLocation(), ECC_Visibility, Params)
		|| Hit.GetComponent() != LiftButton || FVector::Distance(Eye, Hit.ImpactPoint) > ButtonReach) return false;
	const double Now = GetServerTime();
	ButtonPressedAt = Now;
	ForceNetUpdate();
	int32 Aboard = 0, Players = 0;
	CountRiders(Aboard, Players);
	if (Aboard < Players || !CanDepartOnServer())
	{
		UE_LOG(LogDimhallow, Log, TEXT("[Lobby][Server] Lift waits: %d/%d aboard, can start %d"), Aboard, Players, CanDepartOnServer());
		return false;
	}
	DepartTime = Now;
	bStartRequested = false;
	GetWorldTimerManager().SetTimer(DepartTimer, this, &ALobbyLiftActor::FinishDeparture, DepartFadeTime + 0.2f, false);
	UE_LOG(LogDimhallow, Log, TEXT("[Lobby][Server] Lift departs with %d players"), Aboard);
	return true;
}

void ALobbyLiftActor::FinishDeparture()
{
	if (!HasAuthority()) return;
	UGameInstance* GameInstance = GetGameInstance();
	UMultiplayerSessionSubsystem* Sessions = GameInstance ? GameInstance->GetSubsystem<UMultiplayerSessionSubsystem>() : nullptr;
	// 화면이 까매지면 방장이 게임을 시작합니다. 로딩 화면은 맵 이동이 시작될 때 뜹니다.
	if (Sessions && Sessions->CanStartGame())
	{
		bStartRequested = true;
		Sessions->StartGame();
		return;
	}
	UE_LOG(LogDimhallow, Log, TEXT("[Lobby][Server] Lift ride without a room, coming back"));
}

void ALobbyLiftActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (HasAuthority())
	{
		bCanDepart = CanDepartOnServer();
		// 출발했는데 게임이 시작되지 않으면(실패, 또는 방 없이 탄 경우) 리프트를 내리고 화면을 다시 밝힙니다.
		if (DepartTime >= 0.0 && GetServerTime() - DepartTime > DepartFadeTime + FailResetTime)
		{
			UE_LOG(LogDimhallow, Log, TEXT("[Lobby][Server] Game did not start, lift returns (start requested %d)"), bStartRequested);
			DepartTime = -1.0;
			bStartRequested = false;
			ForceNetUpdate();
		}
	}
	UpdateLift();
}

void ALobbyLiftActor::UpdateLift()
{
	if (!LiftActor) return;
	const double Now = GetServerTime();
	LiftActor->SetActorLocation(LiftStart.GetLocation() + FVector(0, 0, GetLiftHeight(Now)));
	// 버튼은 바닥의 기둥에 그대로 있고, 누르면 쑥 들어갔다 나옵니다.
	const float Press = ButtonPressedAt >= 0.0 && Now - ButtonPressedAt < 0.35 ? 1.5f : 0.0f;
	const FTransform Stand = ButtonPost->GetComponentTransform();
	LiftButton->SetWorldLocation(Stand.TransformPosition(LiftButtonPost::ButtonAt - FVector(Press, 0.0f, 0.0f)));
	const FTransform Lift = LiftActor->GetActorTransform();
	// 출발하면 리프트가 다시 내려올 때까지 아무도 리프트에서 내리거나 뛰어내리지 못합니다.
	Cage.Update(Lift, DepartTime >= 0.0);
	if (GetNetMode() == NM_DedicatedServer) return;
	if (DepartTime < 0.0)
	{
		RideSound.Reset();
		// 출발이 취소되면 화면을 다시 밝힙니다.
		if (bFadedOut)
		{
			if (APlayerController* PC = GetWorld()->GetFirstPlayerController(); PC && PC->PlayerCameraManager)
				PC->PlayerCameraManager->StartCameraFade(1.0f, 0.0f, 1.0f, FLinearColor::Black, false, false);
			bFadedOut = false;
		}
		return;
	}
	// 올라가는 동안 모터가 돕니다. 화면이 까매지고 맵을 떠나므로 멈추는 소리는 없습니다.
	FLiftRideSound::FSettings Settings;
	Settings.Move = LiftMoveSound;
	Settings.Arrive = nullptr;
	Settings.Radius = LiftSoundRadius;
	Settings.Volume = LiftSoundVolume;
	RideSound.Update(this, LiftActor->GetRootComponent(), static_cast<float>(Now - DepartTime), RiseTime, Settings);
	// 출발하면 이 컴퓨터의 화면이 천천히 까매집니다.
	if (!bFadedOut)
		if (APlayerController* PC = GetWorld()->GetFirstPlayerController(); PC && PC->PlayerCameraManager)
		{
			PC->PlayerCameraManager->StartCameraFade(0.0f, 1.0f, DepartFadeTime, FLinearColor::Black, false, true);
			bFadedOut = true;
		}
}

FText ALobbyLiftActor::GetInteractionText_Implementation() const
{
	if (!LiftActor || DepartTime >= 0.0) return FText::GetEmpty();
	int32 Aboard = 0, Players = 0;
	CountRiders(Aboard, Players);
	if (Aboard < Players) return FText::FromString(FString::Printf(TEXT("모두 탑승해야 출발합니다 (%d/%d)"), Aboard, Players));
	if (!bCanDepart) return FText::FromString(TEXT("지금은 출발할 수 없습니다"));
	return FText::FromString(FString::Printf(TEXT("게임 시작 (%d/%d 탑승)"), Aboard, Players));
}

void ALobbyLiftActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ALobbyLiftActor, DepartTime);
	DOREPLIFETIME(ALobbyLiftActor, ButtonPressedAt);
	DOREPLIFETIME(ALobbyLiftActor, bCanDepart);
}
