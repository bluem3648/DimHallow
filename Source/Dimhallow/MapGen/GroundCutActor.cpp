// Copyright Epic Games, Inc. All Rights Reserved.

#include "MapGen/GroundCutActor.h"
#include "Components/BoxComponent.h"
#include "MapGen/GroundCutSubsystem.h"

AGroundCutActor::AGroundCutActor()
{
	PrimaryActorTick.bCanEverTick = false;

	Area = CreateDefaultSubobject<UBoxComponent>(TEXT("Area"));
	RootComponent = Area;
	Area->SetBoxExtent(FVector(80.0f, 80.0f, 50.0f));
	Area->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Area->SetGenerateOverlapEvents(false);
	Area->SetCanEverAffectNavigation(false);
	Area->SetHiddenInGame(true);
	Area->SetLineThickness(2.0f);
	Area->ShapeColor = FColor(255, 140, 40);
}

void AGroundCutActor::BeginPlay()
{
	Super::BeginPlay();

	if (UGroundCutSubsystem* Ground = UGroundCutSubsystem::Get(this))
		Ground->AddCut(this, Area->GetComponentTransform(), FVector2D(Area->GetScaledBoxExtent()));
}

void AGroundCutActor::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UGroundCutSubsystem* Ground = UGroundCutSubsystem::Get(this)) Ground->RemoveCuts(this);

	Super::EndPlay(EndPlayReason);
}
