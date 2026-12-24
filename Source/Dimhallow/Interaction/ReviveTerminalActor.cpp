// Copyright Epic Games, Inc. All Rights Reserved.

#include "Interaction/ReviveTerminalActor.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Dimhallow.h"
#include "DimhallowCharacter.h"
#include "Engine/Level.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerState.h"
#include "Interaction/ExitGateActor.h"
#include "Kismet/GameplayStatics.h"
#include "MapGen/StartLiftActor.h"
#include "Match/RoundState.h"
#include "Monster/SoundSourceSubsystem.h"
#include "Net/UnrealNetwork.h"
#include "Shop/RoomBank.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

AReviveTerminalActor::AReviveTerminalActor()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	// 죽은 사람이 멀리 있는 동료를 관전하고 있어도 자기가 불려 오는 중인지 알 수 있게 합니다
	bAlwaysRelevant = true;

	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(RootComponent);
	Mesh->SetCollisionProfileName(TEXT("BlockAll"));
	Mesh->SetReceivesDecals(false);

	Beacon = CreateDefaultSubobject<UPointLightComponent>(TEXT("Beacon"));
	Beacon->SetupAttachment(RootComponent);
	Beacon->SetRelativeLocation(FVector(0.0f, 0.0f, 175.0f));
	Beacon->SetLightColor(FLinearColor(1.0f, 0.08f, 0.03f));
	Beacon->SetAttenuationRadius(700.0f);
	Beacon->SetCastShadows(false);
	Beacon->SetIntensity(0.0f);
	Beacon->SetVisibility(false);

	static ConstructorHelpers::FObjectFinder<USoundBase> Call(TEXT("/Game/Audio/Interaction/Revive_Switch.Revive_Switch"));
	if (Call.Succeeded()) CallSound = Call.Object;
}

void AReviveTerminalActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AReviveTerminalActor, Returning);
	DOREPLIFETIME(AReviveTerminalActor, ReturningName);
}

void AReviveTerminalActor::BeginPlay()
{
	Super::BeginPlay();
	FindLift();
}

void AReviveTerminalActor::FindLift()
{
	// 같은 쉘터 안의 시작 리프트를 씁니다. 쉘터는 한 맵에 하나뿐이지만, 레벨 인스턴스마다 자기 리프트를 찾게 합니다
	if (const ULevel* Level = GetLevel())
		for (AActor* Actor : Level->Actors)
			if (AStartLiftActor* Found = Cast<AStartLiftActor>(Actor))
			{
				Lift = Found;
				break;
			}
	if (!Lift) UE_LOG(LogDimhallow, Warning, TEXT("[Revive] No start lift in %s"), *GetNameSafe(GetLevel()));
}

double AReviveTerminalActor::ServerNow() const
{
	const AGameStateBase* GameState = GetWorld()->GetGameState();
	return GameState ? GameState->GetServerWorldTimeSeconds() : GetWorld()->GetTimeSeconds();
}

ADimhallowCharacter* AReviveTerminalActor::FindDeadTeammate() const
{
	// 플레이어 목록 순서로 첫 번째 죽은 사람입니다. 서버와 각 컴퓨터가 같은 순서로 보므로 안내와 실제 대상이 같습니다
	const AGameStateBase* GameState = GetWorld()->GetGameState();
	if (!GameState) return nullptr;
	for (const APlayerState* Player : GameState->PlayerArray)
	{
		ADimhallowCharacter* Character = Player ? Cast<ADimhallowCharacter>(Player->GetPawn()) : nullptr;
		if (Character && Character->IsDead() && !Character->HasEscaped() && !Character->IsLeaving()) return Character;
	}
	return nullptr;
}

FText AReviveTerminalActor::GetInteractionText_Implementation() const
{
	return NSLOCTEXT("Revive", "Call", "보충 인원 요청");
}

FText AReviveTerminalActor::GetPromptFor(const ADimhallowCharacter* Character, bool& bOutActionable) const
{
	bOutActionable = false;
	const double Now = ServerNow();
	if (Returning || (Lift && Lift->GetCallStartTime() >= 0.0 && !Lift->IsReadyForCall(Now) && Now < Lift->GetCallStartTime() + Lift->GetCallTime()))
	{
		const float Left = Lift ? FMath::Max(static_cast<float>(Lift->GetCallStartTime() + Lift->GetCallTime() - Now), 0.0f) : 0.0f;
		return ReturningName.IsEmpty()
			? NSLOCTEXT("Revive", "LiftBusy", "리프트가 움직이는 중입니다")
			: FText::Format(NSLOCTEXT("Revive", "OnTheWay", "{0} 올라오는 중 {1}초"), FText::FromString(ReturningName), FText::AsNumber(FMath::CeilToInt(Left)));
	}
	if (!Lift || !Lift->IsReadyForCall(Now)) return NSLOCTEXT("Revive", "LiftNotReady", "리프트가 아직 준비되지 않았습니다");
	const ADimhallowCharacter* Dead = FindDeadTeammate();
	if (!Dead) return NSLOCTEXT("Revive", "NobodyDead", "보충할 인원이 없습니다");
	const FText Name = FText::FromString(Dead->GetPlayerState() ? Dead->GetPlayerState()->GetPlayerName() : FString());
	const ARoomBank* Bank = ARoomBank::Find(this);
	if (!Bank || !Bank->CanAfford(Price))
		return FText::Format(NSLOCTEXT("Revive", "TooPoor", "{0} 보충 요청 ${1} — 방 돈이 모자랍니다"), Name, FText::AsNumber(Price));
	bOutActionable = true;
	return FText::Format(NSLOCTEXT("Revive", "CallFor", "{0} 보충 요청 (${1})"), Name, FText::AsNumber(Price));
}

bool AReviveTerminalActor::HandleInteractionRequest(ADimhallowCharacter* Character)
{
	if (!HasAuthority() || !IsValid(Character) || !Character->CanPlay() || !ARoundState::IsPlaying(GetWorld())) return false;
	if (AExitGateActor::GetDepartTime(GetWorld()) >= 0.0 || Returning || !Lift || !Lift->IsReadyForCall(ServerNow())) return false;

	// 클라이언트가 보낸 대상만 믿지 않고, 서버의 눈 위치에서 단말기를 실제로 보고 있는지 다시 봅니다
	const FVector Start = Character->GetPawnViewLocation();
	const FVector End = Start + Character->GetViewRotation().Vector() * Character->GetInteractionDistance();
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(ReviveTerminalAim), false, Character);
	if (!GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Params) || Hit.GetActor() != this) return false;

	ADimhallowCharacter* Dead = FindDeadTeammate();
	ARoomBank* Bank = ARoomBank::Get(this);
	if (!Dead || !Bank || !Bank->TrySpend(Price)) return false;
	if (!Lift->CallOnServer())
	{
		Bank->AddMoney(Price);
		return false;
	}
	Charged = Price;
	Returning = Dead;
	ReturningName = Dead->GetPlayerState() ? Dead->GetPlayerState()->GetPlayerName() : FString();
	ForceNetUpdate();
	MulticastPlayCall();
	UE_LOG(LogDimhallow, Log, TEXT("[Revive][Server] %s paid %d to call back %s"), *Character->GetName(), Price, *GetNameSafe(Dead));
	return true;
}

void AReviveTerminalActor::ArriveOnServer()
{
	// 바닥에 선 리프트 위에, 리프트가 트인 쪽을 보고 빈손으로 나타납니다. 리프트가 그대로 태우고 올라옵니다
	const bool bBack = IsValid(Returning) && Returning->ReturnFromDeathOnServer(Lift->GetDeckBottom(), Lift->GetDeckYaw());
	// 그 사이에 나갔거나 제단에서 먼저 살아났으면 돈을 돌려줍니다. 빈 리프트는 그대로 올라옵니다
	if (!bBack && Charged > 0)
		if (ARoomBank* Bank = ARoomBank::Get(this)) Bank->AddMoney(Charged);
	UE_LOG(LogDimhallow, Log, TEXT("[Revive][Server] %s %s"), *ReturningName, bBack ? TEXT("rides back up") : TEXT("could not come back, money returned"));
	Charged = 0;
	Returning = nullptr;
	ReturningName.Reset();
	ForceNetUpdate();
}

void AReviveTerminalActor::MulticastPlayCall_Implementation()
{
	if (!CallSound || GetNetMode() == NM_DedicatedServer) return;
	USoundAttenuation* Attenuation = NewObject<USoundAttenuation>(GetTransientPackage());
	Attenuation->Attenuation = USoundSourceSubsystem::MakeAttenuation(SoundRadius);
	UGameplayStatics::SpawnSoundAtLocation(this, CallSound, GetActorLocation() + FVector(0, 0, 120), FRotator::ZeroRotator, 1.0f, 1.0f, 0.0f, Attenuation);
}

void AReviveTerminalActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!Lift) return;
	const double Now = ServerNow();
	if (HasAuthority() && Returning && Now >= Lift->GetCallStartTime() + Lift->GetCallBottomTime()) ArriveOnServer();
	else if (HasAuthority() && !Returning && Charged > 0) Charged = 0;

	if (GetNetMode() == NM_DedicatedServer) return;
	// 리프트가 불려 다녀오는 동안 경광등이 깜빡입니다
	const bool bBusy = Lift->GetCallStartTime() >= 0.0 && Now >= Lift->GetCallStartTime() && Now < Lift->GetCallStartTime() + Lift->GetCallTime();
	const float Pulse = bBusy ? FMath::Max(FMath::Sin(static_cast<float>(Now) * BeaconRate * 2.0f * PI), 0.0f) : 0.0f;
	Beacon->SetVisibility(Pulse > 0.0f);
	Beacon->SetIntensity(BeaconIntensity * Pulse);
}
