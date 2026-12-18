// Copyright Epic Games, Inc. All Rights Reserved.


#include "Monster/MonsterSafeZone.h"
#include "Components/BillboardComponent.h"
#include "Components/BoxComponent.h"
#include "Components/TextRenderComponent.h"
#include "MapGen/GroundCutSubsystem.h"
#include "Engine/World.h"
#include "NavAreas/NavArea_Null.h"
#include "NavModifierComponent.h"

TArray<TWeakObjectPtr<AMonsterSafeZone>> AMonsterSafeZone::Zones;

AMonsterSafeZone::AMonsterSafeZone()
{
	PrimaryActorTick.bCanEverTick = false;

	// the box only marks the volume. It is query only with every response ignored, so nothing bumps into it,
	// but it still has a shape the navigation modifier can read
	Area = CreateDefaultSubobject<UBoxComponent>(TEXT("Area"));
	RootComponent = Area;
	Area->SetBoxExtent(FVector(400.0f, 400.0f, 200.0f));
	Area->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Area->SetCollisionObjectType(ECC_WorldStatic);
	Area->SetCollisionResponseToAllChannels(ECR_Ignore);
	Area->SetGenerateOverlapEvents(false);
	Area->SetCanEverAffectNavigation(true);
	Area->SetHiddenInGame(true);
	Area->SetLineThickness(4.0f);
	Area->ShapeColor = FColor(80, 255, 160);

	// cuts the box out of the navigation mesh, so a monster cannot even path through it
	NavBlock = CreateDefaultSubobject<UNavModifierComponent>(TEXT("NavBlock"));
	NavBlock->SetAreaClass(UNavArea_Null::StaticClass());

	Label = CreateDefaultSubobject<UTextRenderComponent>(TEXT("Label"));
	Label->SetupAttachment(RootComponent);
	Label->SetHorizontalAlignment(EHTA_Center);
	Label->SetVerticalAlignment(EVRTA_TextCenter);
	Label->SetWorldSize(60.0f);
	Label->SetText(FText::FromString(TEXT("Monster Safe Zone")));
	Label->SetTextRenderColor(FColor(80, 255, 160));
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

void AMonsterSafeZone::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	Label->SetRelativeLocation(FVector(0.0f, 0.0f, Area->GetUnscaledBoxExtent().Z + 40.0f));
	// used only when the box has no physics shape to read, for example right after streaming in
	NavBlock->FailsafeExtent = Area->GetScaledBoxExtent();
}

void AMonsterSafeZone::BeginPlay()
{
	Super::BeginPlay();

	Zones.AddUnique(this);

	// 쉘터는 땅을 파지 않고 지면 위에 지어서 맵 지형이 바닥과 같은 높이로 지나가며 깜빡입니다. 상자 아래 지형을 그리지 않습니다.
	if (bCutGround && Area)
		if (UGroundCutSubsystem* Ground = UGroundCutSubsystem::Get(this))
			Ground->AddCut(this, Area->GetComponentTransform(), FVector2D(Area->GetScaledBoxExtent()));
}

void AMonsterSafeZone::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	Zones.Remove(this);
	if (UGroundCutSubsystem* Ground = UGroundCutSubsystem::Get(this)) Ground->RemoveCuts(this);

	Super::EndPlay(EndPlayReason);
}

bool AMonsterSafeZone::Contains(const FVector& Point) const
{
	if (!Area)
	{
		return false;
	}

	// the inverse transform takes the scale out, so the point is compared against the unscaled extent
	const FVector Local = Area->GetComponentTransform().InverseTransformPosition(Point);
	const FVector Extent = Area->GetUnscaledBoxExtent();

	return FMath::Abs(Local.X) <= Extent.X && FMath::Abs(Local.Y) <= Extent.Y && FMath::Abs(Local.Z) <= Extent.Z;
}

bool AMonsterSafeZone::IsPointSafe(const UObject* WorldContext, const FVector& Point)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;

	if (!World || Zones.IsEmpty())
	{
		return false;
	}

	for (auto It = Zones.CreateIterator(); It; ++It)
	{
		const AMonsterSafeZone* Zone = It->Get();

		// zones of other worlds (another play in editor window, say) are not ours to answer for
		if (!Zone)
		{
			It.RemoveCurrent();
		}
		else if (Zone->GetWorld() == World && Zone->Contains(Point))
		{
			return true;
		}
	}

	return false;
}

bool AMonsterSafeZone::IsActorSafe(const AActor* Actor)
{
	return Actor && IsPointSafe(Actor, Actor->GetActorLocation());
}
