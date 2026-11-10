#include "GeneratorActor.h"
#include "Interaction/RepairLoopSound.h"
#include "Components/AudioComponent.h"
#include "Sound/SoundBase.h"
#include "Sound/SoundAttenuation.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"
#include "Monster/SoundSourceComponent.h"
#include "Monster/SoundSourceSubsystem.h"
#include "Monster/LightSourceComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "UObject/ConstructorHelpers.h"
#include "gogamesoCharacter.h"
#include "gogameso.h"
#include "Net/UnrealNetwork.h"
#include "Components/PointLightComponent.h"
#include "GameFramework/PlayerController.h"
#include "Engine/World.h"

AGeneratorActor::AGeneratorActor()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.05f;
	bReplicates = true;
	// 생성 맵은 발전기끼리 수백 m 떨어져 있어서, 멀리 있는 플레이어도 켜짐 상태를 바로 받도록 항상 보냅니다(맵에 몇 개뿐이라 부담이 없습니다)
	bAlwaysRelevant = true;
	SetReplicateMovement(false);
	GeneratorMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("GeneratorMesh"));
	SetRootComponent(GeneratorMesh);
	// 바로 배치해서 테스트할 수 있는 임시 모양입니다. BP_Generator에서 교체할 수 있습니다.
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (Cube.Succeeded()) GeneratorMesh->SetStaticMesh(Cube.Object);
	GeneratorMesh->SetRelativeScale3D(FVector(0.8f, 0.6f, 1.2f));
	GeneratorMesh->SetCollisionProfileName(TEXT("BlockAll"));
	GeneratorMesh->SetSimulatePhysics(false);
	StatusLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("StatusLight"));
	StatusLight->SetupAttachment(GeneratorMesh);
	StatusLight->SetRelativeLocation(FVector(0, 0, 70));
	StatusLight->SetIntensity(1500);
	StatusLight->SetAttenuationRadius(250);
	StatusLight->SetLightColor(FLinearColor::Red);
	StatusLight->SetCastShadows(false);
	RepairLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("RepairLight"));
	RepairLight->SetupAttachment(GeneratorMesh);
	RepairLight->SetRelativeLocation(FVector(0, 0, 95));
	RepairLight->SetIntensityUnits(ELightUnits::Candelas);
	RepairLight->SetIntensity(RepairLightIntensity);
	RepairLight->SetAttenuationRadius(850.f);
	RepairLight->SetLightColor(FLinearColor(1.f, 0.55f, 0.15f));
	RepairLight->SetVisibility(false);
	RepairAudio = CreateDefaultSubobject<UAudioComponent>(TEXT("RepairAudio"));
	RepairAudio->SetupAttachment(GeneratorMesh);
	RepairAudio->bAutoActivate = false;
	RepairAudio->bOverrideAttenuation = true;
	PoweredAudio = CreateDefaultSubobject<UAudioComponent>(TEXT("PoweredAudio"));
	PoweredAudio->SetupAttachment(GeneratorMesh);
	PoweredAudio->bAutoActivate = false;
	PoweredAudio->bOverrideAttenuation = true;
	static ConstructorHelpers::FObjectFinder<USoundBase> DefaultStart(TEXT("/Game/Audio/Environment/Generator_Ignition.Generator_Ignition"));
	if (DefaultStart.Succeeded()) StartSound = DefaultStart.Object;
	static ConstructorHelpers::FObjectFinder<USoundBase> DefaultRunning(TEXT("/Game/Audio/Environment/Generator_Running.Generator_Running"));
	if (DefaultRunning.Succeeded()) RunningSound = DefaultRunning.Object;
	RepairNoise = CreateDefaultSubobject<USoundSourceComponent>(TEXT("RepairNoise"));
	RepairLightSource = CreateDefaultSubobject<ULightSourceComponent>(TEXT("RepairLightSource"));
	RepairLightSource->TargetLightName = TEXT("RepairLight");
	RepairLightSource->bIgnoreAfterAttack = false;
}

void AGeneratorActor::BeginPlay()
{
	Super::BeginPlay();
	RepairNoise->Radius = RepairNoiseRadius;
	RepairAudio->AttenuationOverrides = USoundSourceSubsystem::MakeAttenuation(RepairNoiseRadius);
	if (GetNetMode() != NM_DedicatedServer)
		RepairAudio->SetSound(RepairSound ? RepairSound.Get() : NewObject<URepairLoopSound>(this));
	OnRep_Repairing();
	PoweredAudio->AttenuationOverrides = USoundSourceSubsystem::MakeAttenuation(PoweredSoundRadius);
	PoweredAudio->OnAudioFinished.AddDynamic(this, &AGeneratorActor::OnPoweredAudioFinished);
	if (GetNetMode() != NM_DedicatedServer) PoweredAudio->SetSound(RunningSound);
	RefreshPoweredAudio();
}

void AGeneratorActor::RefreshPoweredAudio()
{
	// 시작 전에 받은 상태는 BeginPlay에서 소리를 정한 뒤 다시 처리합니다.
	if (!PoweredAudio->Sound || !IsPowered() || PoweredAudio->IsPlaying() || GetWorldTimerManager().IsTimerActive(RunningSoundTimer)) return;
	// 눈앞에서 켜질 때만 시동 소리부터 냅니다. 이미 켜진 발전기(나중에 들어온 플레이어)는 돌아가는 소리만 냅니다.
	const float StartLength = StartSound ? StartSound->GetDuration() : 0.0f;
	if (StartLength > 0.0f && StartLength < INDEFINITELY_LOOPING_DURATION && HasActorBegunPlay())
	{
		// 시동 소리는 따로 내고, 끝나는 순간에 돌아가는 소리를 시작해 끊김 없이 이어 붙입니다.
		USoundAttenuation* Attenuation = NewObject<USoundAttenuation>(GetTransientPackage());
		Attenuation->Attenuation = PoweredAudio->AttenuationOverrides;
		UGameplayStatics::SpawnSoundAttached(StartSound, PoweredAudio, NAME_None, FVector::ZeroVector, EAttachLocation::KeepRelativeOffset,
			true, 1.f, 1.f, 0.f, Attenuation);
		GetWorldTimerManager().SetTimer(RunningSoundTimer, this, &AGeneratorActor::StartRunningSound, StartLength, false);
		return;
	}
	StartRunningSound();
}

void AGeneratorActor::StartRunningSound()
{
	if (IsPowered() && PoweredAudio->Sound && !PoweredAudio->IsPlaying()) PoweredAudio->Play();
}

void AGeneratorActor::OnPoweredAudioFinished()
{
	// 반복 재생 에셋이면 여기 오지 않습니다. 반복이 꺼진 에셋으로 바꿔도 계속 돌아가게 합니다.
	if (IsPowered() && PoweredAudio->Sound) PoweredAudio->Play();
}

void AGeneratorActor::RefreshRepairEffects()
{
	if (!HasAuthority()) return;
	const bool bActive = !IsPowered() && !Repairers.IsEmpty();
	RepairNoise->SetPlaying(bActive);
	if (bRepairing == bActive) return;
	bRepairing = bActive;
	OnRep_Repairing();
	ForceNetUpdate();
}

void AGeneratorActor::OnRep_Repairing()
{
	const bool bActive = bRepairing && !IsPowered();
	RepairLight->SetVisibility(bActive);
	if (GetNetMode() == NM_DedicatedServer) return;
	if (bActive && !RepairAudio->IsPlaying()) RepairAudio->Play();
	else if (!bActive) RepairAudio->Stop();
}

FText AGeneratorActor::GetInteractionText_Implementation() const
{
	return IsPowered() ? NSLOCTEXT("Generator", "Powered", "발전기 가동 완료") : NSLOCTEXT("Generator", "Repair", "발전기 수리");
}

bool AGeneratorActor::CanRepair(const AgogamesoCharacter* Character) const
{
	if (!IsValid(Character) || !Character->CanPlay() || Character->IsActorBeingDestroyed() || IsActorBeingDestroyed() || IsPowered()) return false;
	const APlayerController* PC = Cast<APlayerController>(Character->GetController());
	if (!PC || PC->GetPawn() != Character || PC->IsLookInputIgnored()) return false;
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(RepairRange), false, Character);
	const FVector Eye = Character->GetPawnViewLocation();
	return GetWorld()->LineTraceSingleByChannel(Hit, Eye, GetActorLocation(), ECC_Visibility, Params)
		&& Hit.GetActor() == this && FVector::Dist(Eye, Hit.ImpactPoint) <= 250.0f;
}

bool AGeneratorActor::HandleInteractionRequest(AgogamesoCharacter* Character)
{
	if (!HasAuthority() || !CanRepair(Character)) return false;
	if (Character->GetRepairGenerator() == this) { StopRepair(Character); return true; }
	Character->StopRepairOnServer();
	Repairers.AddUnique(Character);
	Character->BeginRepairOnServer(this);
	RefreshRepairEffects();
	UE_LOG(Loggogameso, Log, TEXT("[Generator][Server] Repair started: %s / %s"), *GetName(), *Character->GetName());
	return true;
}

void AGeneratorActor::StopRepair(AgogamesoCharacter* Character)
{
	if (!HasAuthority()) return;
	Repairers.Remove(Character);
	if (IsValid(Character) && Character->GetRepairGenerator() == this) Character->ClearRepairOnServer();
	RefreshRepairEffects();
}

void AGeneratorActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (bRepairing && GetNetMode() != NM_DedicatedServer)
		RepairLight->SetIntensity(RepairLightIntensity * (0.8f + 0.2f * FMath::Sin(GetWorld()->GetTimeSeconds() * 18.f)));
	if (!HasAuthority() || IsPowered()) return;
	// 복사본을 순회하므로 중단/완료로 원본 배열이 바뀌어도 안전합니다.
	const auto Current = Repairers;
	for (AgogamesoCharacter* Character : Current)
	{
		if (!CanRepair(Character) || Character->GetRepairGenerator() != this) StopRepair(Character);
		else Character->TickRepairOnServer();
	}
	if (Repairers.Num() > 0) SetProgress(RepairProgress + DeltaSeconds * Repairers.Num() / FMath::Max(RepairSeconds, 1.0f));
}

void AGeneratorActor::SetProgress(float Value)
{
	if (!HasAuthority()) return;
	RepairProgress = FMath::Clamp(Value, 0.0f, 1.0f);
	OnRep_Progress();
	if (IsPowered())
	{
		const auto Current = Repairers;
		for (AgogamesoCharacter* Character : Current) StopRepair(Character);
		UE_LOG(Loggogameso, Log, TEXT("[Generator][Server] Powered: %s"), *GetName());
		ForceNetUpdate();
	}
}

void AGeneratorActor::ApplySkillResult(int32 Result)
{
	if (!HasAuthority() || IsPowered()) return;
	if (Result == 2) SetProgress(RepairProgress + GreatBonus);
	else if (Result == 3) SetProgress(RepairProgress - FailurePenalty);
	ForceNetUpdate();
}

void AGeneratorActor::OnRep_Progress()
{
	StatusLight->SetLightColor(IsPowered() ? FLinearColor::Green : FLinearColor::Red);
	OnRep_Repairing();
	RefreshPoweredAudio();
}

void AGeneratorActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AGeneratorActor, RepairProgress);
	DOREPLIFETIME(AGeneratorActor, bRepairing);
}

void AGeneratorActor::EndPlay(const EEndPlayReason::Type Reason)
{
	// 정리 중에 멈춘 소리가 다시 재생되지 않게 합니다.
	PoweredAudio->OnAudioFinished.RemoveAll(this);
	GetWorldTimerManager().ClearTimer(RunningSoundTimer);
	if (HasAuthority())
	{
		const auto Current = Repairers;
		for (AgogamesoCharacter* Character : Current) StopRepair(Character);
	}
	Super::EndPlay(Reason);
}
