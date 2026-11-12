// Copyright Epic Games, Inc. All Rights Reserved.


#include "MapGen/MapGenAnchorSlot.h"
#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "Components/TextRenderComponent.h"

AMapGenAnchorSlot::AMapGenAnchorSlot()
{
	PrimaryActorTick.bCanEverTick = false;

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	// the footprint is a visual aid only
	Footprint = CreateDefaultSubobject<UBoxComponent>(TEXT("Footprint"));
	Footprint->SetupAttachment(RootComponent);
	Footprint->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Footprint->SetHiddenInGame(true);
	Footprint->SetLineThickness(20.0f);

	// label lies flat so it reads from the top view
	Label = CreateDefaultSubobject<UTextRenderComponent>(TEXT("Label"));
	Label->SetupAttachment(RootComponent);
	Label->SetRelativeLocationAndRotation(FVector(0.0f, 0.0f, 50.0f), FRotator(90.0f, 0.0f, 180.0f));
	Label->SetHorizontalAlignment(EHTA_Center);
	Label->SetVerticalAlignment(EVRTA_TextCenter);
	Label->SetWorldSize(400.0f);
	Label->SetHiddenInGame(true);
}

float AMapGenAnchorSlot::GetHalfExtentCm(EMapGenSlotSize Size)
{
	switch (Size)
	{
	case EMapGenSlotSize::M:
		return 2000.0f;
	case EMapGenSlotSize::L:
		return 3000.0f;
	default:
		return 1000.0f;
	}
}

void AMapGenAnchorSlot::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	const float Half = GetHalfExtentCm(SizeGrade);
	Footprint->SetBoxExtent(FVector(Half, Half, 300.0f));
	Footprint->SetRelativeLocation(FVector(0.0f, 0.0f, 300.0f));

	// S green, M yellow, L red
	static const FColor GradeColors[] = { FColor(80, 220, 80), FColor(240, 200, 40), FColor(230, 60, 60) };
	Footprint->ShapeColor = GradeColors[static_cast<uint8>(SizeGrade)];

	static const TCHAR* GradeNames[] = { TEXT("S"), TEXT("M"), TEXT("L") };
	Label->SetText(FText::FromString(FString::Printf(TEXT("%s-%02d%s"), GradeNames[static_cast<uint8>(SizeGrade)], SlotIndex, bCanHostRequired ? TEXT(" *") : TEXT(""))));
	Label->SetTextRenderColor(Footprint->ShapeColor);
}
