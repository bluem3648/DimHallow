#include "GeneratorActor.h"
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
}

FText AGeneratorActor::GetInteractionText_Implementation() const
{
	return IsPowered() ? NSLOCTEXT("Generator", "Powered", "발전기 가동 완료") : NSLOCTEXT("Generator", "Repair", "발전기 수리");
}

bool AGeneratorActor::CanRepair(const AgogamesoCharacter* Character) const
{
	if (!IsValid(Character) || Character->IsOutOfPlay() || Character->IsActorBeingDestroyed() || IsActorBeingDestroyed() || IsPowered()) return false;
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
	UE_LOG(Loggogameso, Log, TEXT("[Generator][Server] Repair started: %s / %s"), *GetName(), *Character->GetName());
	return true;
}

void AGeneratorActor::StopRepair(AgogamesoCharacter* Character)
{
	if (!HasAuthority()) return;
	Repairers.Remove(Character);
	if (IsValid(Character) && Character->GetRepairGenerator() == this) Character->ClearRepairOnServer();
}

void AGeneratorActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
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
}

void AGeneratorActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AGeneratorActor, RepairProgress);
}

void AGeneratorActor::EndPlay(const EEndPlayReason::Type Reason)
{
	if (HasAuthority())
	{
		const auto Current = Repairers;
		for (AgogamesoCharacter* Character : Current) StopRepair(Character);
	}
	Super::EndPlay(Reason);
}
