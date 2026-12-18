// Copyright Epic Games, Inc. All Rights Reserved.


#include "MapGen/MapGenItemArea.h"
#include "Components/BillboardComponent.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/World.h"
#include "Items/ItemBase.h"
#include "UObject/Package.h"

AMapGenItemArea::AMapGenItemArea()
{
	PrimaryActorTick.bCanEverTick = false;

	// the box is a visual aid only; the item lands on whatever floor is inside it
	Area = CreateDefaultSubobject<UBoxComponent>(TEXT("Area"));
	RootComponent = Area;
	Area->SetBoxExtent(FVector(100.0f, 100.0f, 100.0f));
	Area->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Area->SetHiddenInGame(true);
	Area->SetLineThickness(4.0f);
	Area->ShapeColor = FColor(255, 140, 0);

	Label = CreateDefaultSubobject<UTextRenderComponent>(TEXT("Label"));
	Label->SetupAttachment(RootComponent);
	Label->SetHorizontalAlignment(EHTA_Center);
	Label->SetVerticalAlignment(EVRTA_TextCenter);
	Label->SetWorldSize(40.0f);
	Label->SetTextRenderColor(FColor(255, 140, 0));
	Label->SetHiddenInGame(true);

#if WITH_EDITORONLY_DATA
	Sprite = CreateEditorOnlyDefaultSubobject<UBillboardComponent>(TEXT("Sprite"));
	if (Sprite)
	{
		Sprite->SetupAttachment(RootComponent);
		Sprite->SetHiddenInGame(true);
	}
#endif
}

void AMapGenItemArea::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	Label->SetRelativeLocation(FVector(0.0f, 0.0f, Area->GetUnscaledBoxExtent().Z + 30.0f));
	Label->SetText(FText::FromString(bBoughtItems ? TEXT("Bought Items") : bStartingItems ? TEXT("Start Item") : TEXT("Item")));
	Area->ShapeColor = bStartingItems ? FColor(80, 200, 255) : FColor(255, 140, 0);
	Label->SetTextRenderColor(Area->ShapeColor);
}

FVector AMapGenItemArea::GetAreaExtent() const
{
	return Area->GetScaledBoxExtent();
}

AMapGenItemArea* AMapGenItemArea::SpawnNextTableArea(const FVector& Step) const
{
	UWorld* World = GetWorld();
	if (!World) return nullptr;
	// 이 영역을 본떠 상자 크기·테이블 메시·배율을 그대로 가져갑니다.
	FActorSpawnParameters Params;
	Params.Template = const_cast<AMapGenItemArea*>(this);
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AMapGenItemArea* Next = World->SpawnActor<AMapGenItemArea>(GetClass(), FTransform(GetActorRotation(), GetActorLocation() + Step, GetActorScale3D()), Params);
	if (!Next) return nullptr;
	Next->SetActorLocationAndRotation(GetActorLocation() + Step, GetActorRotation());
	Next->bBoughtItems = true;
	Next->bStartingItems = false;
	Next->TableOrder = TableOrder + 1;
	return Next;
}

bool AMapGenItemArea::PlaceItem(AItemBase* Item, const FRandomStream& Rng) const
{
	UWorld* World = GetWorld();
	UStaticMeshComponent* ItemMesh = Item ? const_cast<UStaticMeshComponent*>(Item->GetItemMesh()) : nullptr;
	if (!World || !ItemMesh)
	{
		return false;
	}

	const FTransform BoxTransform = Area->GetComponentTransform();
	const FVector Extent = Area->GetUnscaledBoxExtent();

	FCollisionQueryParams Params(SCENE_QUERY_STAT(MapGenItemArea), false, this);
	Params.AddIgnoredActor(Item);

	for (int32 Try = 0; Try < MaxTries; ++Try)
	{
		// trace from the top of the box to its bottom so shelves above the box are ignored
		const FVector2D Local(Rng.FRandRange(-Extent.X, Extent.X), Rng.FRandRange(-Extent.Y, Extent.Y));
		const FVector Start = BoxTransform.TransformPosition(FVector(Local.X, Local.Y, Extent.Z));
		const FVector End = BoxTransform.TransformPosition(FVector(Local.X, Local.Y, -Extent.Z));
		const float Yaw = bRandomYaw ? Rng.FRandRange(0.0f, 360.0f) : GetActorRotation().Yaw;

		// same floor rules as dropping an item: flat, and not on top of another item
		FHitResult FloorHit;
		if (!World->LineTraceSingleByChannel(FloorHit, Start, End, ECC_Visibility, Params) ||
			FloorHit.ImpactNormal.Z < 0.9f || Cast<AItemBase>(FloorHit.GetActor()))
		{
			continue;
		}

		// put the bottom of the mesh on the floor, then make sure it does not sink into anything
		Item->SetActorLocationAndRotation(FloorHit.ImpactPoint, FRotator(0.0f, Yaw, 0.0f));
		ItemMesh->UpdateBounds();
		const FBox Bounds = ItemMesh->Bounds.GetBox();
		const FVector Lift(0.0f, 0.0f, FloorHit.ImpactPoint.Z - Bounds.Min.Z + 2.0f);
		const FVector Center = Bounds.GetCenter() + Lift;
		const FCollisionShape Shape = FCollisionShape::MakeBox(Bounds.GetExtent() - FVector(1.0f));
		if (World->OverlapBlockingTestByChannel(Center, FQuat::Identity, ECC_Visibility, Shape, Params))
		{
			continue;
		}

		Item->SetActorLocation(Item->GetActorLocation() + Lift);
		return true;
	}
	return false;
}

FString AMapGenItemArea::GetSeedKey() const
{
	// streamed module packages are named after MapGen_Slot##_<ModuleId>, so the package tells slots apart
	return GetPackage()->GetName() + TEXT("/") + GetName();
}
