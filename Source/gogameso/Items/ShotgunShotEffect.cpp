#include "Items/ShotgunShotEffect.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

AShotgunShotEffect::AShotgunShotEffect()
{
	PrimaryActorTick.bCanEverTick = false;
	Trails = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Trails"));
	SetRootComponent(Trails);
	Trails->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Trails->SetCanEverAffectNavigation(false);
	Trails->SetCastShadow(false);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Glow(TEXT("/Engine/EngineMaterials/EmissiveMeshMaterial.EmissiveMeshMaterial"));
	if (Cube.Succeeded()) Trails->SetStaticMesh(Cube.Object);
	if (Glow.Succeeded()) Trails->SetMaterial(0, Glow.Object);
}

void AShotgunShotEffect::Initialize(const FVector& Start, const TArray<FVector_NetQuantize>& Ends, float Width, float Lifetime)
{
	if (UMaterialInstanceDynamic* Glow = Trails->CreateDynamicMaterialInstance(0))
		Glow->SetVectorParameterValue(TEXT("Color"), FLinearColor(8.f, 4.f, 1.f));
	for (const FVector& End : Ends)
	{
		const FVector Delta = End - Start;
		if (Delta.IsNearlyZero()) continue;
		Trails->AddInstance(FTransform(Delta.Rotation(), (Start + End) * 0.5,
			FVector(Delta.Size(), Width, Width) / 100.0), true);
	}
	SetLifeSpan(FMath::Max(Lifetime, 0.01f));
}
