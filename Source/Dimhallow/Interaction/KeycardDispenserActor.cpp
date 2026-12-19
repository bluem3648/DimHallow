// Copyright Epic Games, Inc. All Rights Reserved.

#include "Interaction/KeycardDispenserActor.h"
#include "DimhallowCharacter.h"
#include "Dimhallow.h"
#include "Items/KeycardItem.h"
#include "Match/RoundState.h"
#include "Monster/SoundSourceSubsystem.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

AKeycardDispenserActor::AKeycardDispenserActor()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.05f;
	bReplicates = true;

	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(RootComponent);
	Mesh->SetCollisionProfileName(TEXT("BlockAll"));
	Mesh->SetReceivesDecals(false);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Model(TEXT("/Game/MapGen/Modules/Shelter/Meshes/SM_Shelter_KeycardDispenser.SM_Shelter_KeycardDispenser"));
	if (Model.Succeeded()) Mesh->SetStaticMesh(Model.Object);

	Lamp = CreateDefaultSubobject<UPointLightComponent>(TEXT("Lamp"));
	Lamp->SetupAttachment(RootComponent);
	Lamp->SetRelativeLocation(FVector(0.0f, 0.0f, 163.0f));
	Lamp->SetIntensityUnits(ELightUnits::Candelas);
	Lamp->SetAttenuationRadius(450.0f);
	Lamp->SetCastShadows(false);
	Lamp->SetIntensity(0.0f);

	static ConstructorHelpers::FObjectFinder<USoundBase> Print(TEXT("/Game/Audio/Interaction/Shop_Buy.Shop_Buy"));
	if (Print.Succeeded()) PrintSound = Print.Object;
}

FText AKeycardDispenserActor::GetInteractionText_Implementation() const
{
	return NSLOCTEXT("Keycard", "Dispenser", "키카드 발권기");
}

FText AKeycardDispenserActor::GetPromptFor(const ADimhallowCharacter* Character, bool& bOutActionable) const
{
	bOutActionable = false;
	const ARoundState* Round = ARoundState::Find(GetWorld());
	if (!Round) return GetInteractionText_Implementation();
	switch (Round->KeycardState)
	{
	case EKeycardState::Waiting:
		return FText::Format(NSLOCTEXT("Keycard", "NeedQuota", "할당량을 채우면 키카드가 발급됩니다 (남은 ${0})"),
			FText::AsNumber(FMath::Max(0, Round->Quota - Round->QuotaProgress)));
	case EKeycardState::Ready:
		bOutActionable = ARoundState::IsPlaying(GetWorld());
		return NSLOCTEXT("Keycard", "Print", "탈출 키카드 발급");
	default:
		return NSLOCTEXT("Keycard", "Printed", "키카드를 이미 발급했습니다");
	}
}

bool AKeycardDispenserActor::HandleInteractionRequest(ADimhallowCharacter* Character)
{
	if (!HasAuthority() || !IsValid(Character) || !Character->CanPlay() || !ARoundState::IsPlaying(GetWorld())) return false;
	// 클라이언트가 보낸 대상만 믿지 않고, 서버의 눈 위치에서 발권기를 실제로 보고 있는지 다시 봅니다
	const FVector Start = Character->GetPawnViewLocation();
	const FVector End = Start + Character->GetViewRotation().Vector() * Character->GetInteractionDistance();
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(KeycardDispenserAim), false, Character);
	if (!GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Params) || Hit.GetActor() != this) return false;
	const AKeycardItem* Card = PrintKeycard();
	if (Card) UE_LOG(LogDimhallow, Log, TEXT("[Quota][Server] %s printed the keycard"), *Character->GetName());
	return Card != nullptr;
}

AKeycardItem* AKeycardDispenserActor::PrintKeycard()
{
	ARoundState* Round = ARoundState::Find(GetWorld());
	if (!HasAuthority() || !Round || Round->KeycardState != EKeycardState::Ready) return nullptr;
	// 받침 위, 카드가 놓일 자리에 카드 아래면이 닿게 놓습니다
	const FRotator Rotation(0.0f, GetActorRotation().Yaw + 90.0f, 0.0f);
	FActorSpawnParameters Spawn;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AKeycardItem* Card = GetWorld()->SpawnActor<AKeycardItem>(AKeycardItem::StaticClass(), GetActorTransform().TransformPosition(TrayOffset), Rotation, Spawn);
	if (!Card) return nullptr;
	const UStaticMeshComponent* CardMesh = Card->GetItemMesh();
	const FBoxSphereBounds Bounds = CardMesh && CardMesh->GetStaticMesh() ? CardMesh->GetStaticMesh()->GetBounds() : FBoxSphereBounds(FVector::ZeroVector, FVector(6.0f, 4.0f, 0.2f), 7.0f);
	const FVector Centre = GetActorTransform().TransformPosition(TrayOffset) + FVector(0.0f, 0.0f, Bounds.BoxExtent.Z + 0.3f);
	Card->OnDropped(Centre - Rotation.RotateVector(Bounds.Origin), Rotation);
	Round->SetKeycardState(EKeycardState::Delivered);
	MulticastPlayPrint();
	return Card;
}

void AKeycardDispenserActor::MulticastPlayPrint_Implementation()
{
	if (!PrintSound || GetNetMode() == NM_DedicatedServer) return;
	USoundAttenuation* Attenuation = NewObject<USoundAttenuation>(GetTransientPackage());
	Attenuation->Attenuation = USoundSourceSubsystem::MakeAttenuation(SoundRadius);
	UGameplayStatics::SpawnSoundAtLocation(this, PrintSound, GetActorTransform().TransformPosition(TrayOffset), FRotator::ZeroRotator, 1.0f, 1.0f, 0.0f, Attenuation);
}

void AKeycardDispenserActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (GetNetMode() == NM_DedicatedServer) return;
	// 할당량을 채우는 중이면 붉게 은은히, 키카드가 기다리면 호박색으로 깜빡이고, 뽑아 가면 꺼집니다
	const ARoundState* Round = ARoundState::Find(GetWorld());
	const EKeycardState State = Round ? Round->KeycardState : EKeycardState::Waiting;
	if (State == EKeycardState::Ready)
	{
		const float Pulse = FMath::Max(FMath::Sin(GetWorld()->GetTimeSeconds() * FlashRate * 2.0f * PI), 0.0f);
		Lamp->SetLightColor(FLinearColor(1.0f, 0.55f, 0.08f));
		Lamp->SetIntensity(ReadyIntensity * Pulse);
	}
	else if (State == EKeycardState::Waiting)
	{
		Lamp->SetLightColor(FLinearColor(1.0f, 0.1f, 0.04f));
		Lamp->SetIntensity(WaitingIntensity);
	}
	else Lamp->SetIntensity(0.0f);
}
