// Copyright Epic Games, Inc. All Rights Reserved.


#include "MapGen/MapGenStartPoint.h"
#include "Components/ArrowComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/TextRenderComponent.h"

AMapGenStartPoint::AMapGenStartPoint()
{
	PrimaryActorTick.bCanEverTick = false;

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	// a standing player drawn from the floor up, for placing the points by eye
	Capsule = CreateDefaultSubobject<UCapsuleComponent>(TEXT("Capsule"));
	Capsule->SetupAttachment(RootComponent);
	Capsule->InitCapsuleSize(34.0f, 88.0f);
	Capsule->SetRelativeLocation(FVector(0.0f, 0.0f, 88.0f));
	Capsule->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Capsule->SetHiddenInGame(true);
	Capsule->ShapeColor = FColor(80, 200, 255);

	Arrow = CreateDefaultSubobject<UArrowComponent>(TEXT("Arrow"));
	Arrow->SetupAttachment(Capsule);
	Arrow->SetArrowColor(FLinearColor(0.3f, 0.8f, 1.0f));
	Arrow->SetHiddenInGame(true);

	Label = CreateDefaultSubobject<UTextRenderComponent>(TEXT("Label"));
	Label->SetupAttachment(RootComponent);
	Label->SetRelativeLocation(FVector(0.0f, 0.0f, 210.0f));
	Label->SetHorizontalAlignment(EHTA_Center);
	Label->SetVerticalAlignment(EVRTA_TextCenter);
	Label->SetWorldSize(30.0f);
	Label->SetTextRenderColor(FColor(80, 200, 255));
	Label->SetHiddenInGame(true);
}

void AMapGenStartPoint::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	Label->SetText(FText::FromString(FString::Printf(TEXT("Start %d"), Order)));
}
