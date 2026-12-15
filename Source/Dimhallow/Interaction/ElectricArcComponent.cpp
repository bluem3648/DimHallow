#include "Interaction/ElectricArcComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

UElectricArcComponent::UElectricArcComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	SetMobility(EComponentMobility::Movable);
	SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SetGenerateOverlapEvents(false);
	SetCastShadow(false);
	SetReceivesDecals(false);
	SetCanEverAffectNavigation(false);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (Cube.Succeeded()) SetStaticMesh(Cube.Object);
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Glow(TEXT("/Game/Items/Materials/M_ElectricArc.M_ElectricArc"));
	if (Glow.Succeeded()) SetMaterial(0, Glow.Object);
}

UElectricArcComponent* UElectricArcComponent::Spawn(AActor* Owner, USceneComponent* Parent, const FBox& Box, float Thickness, float LightRadius, float Duration)
{
	UWorld* World = Owner ? Owner->GetWorld() : nullptr;
	if (!World || World->GetNetMode() == NM_DedicatedServer || !Box.IsValid) return nullptr;

	UElectricArcComponent* Arc = NewObject<UElectricArcComponent>(Owner);
	const FVector Scale = Parent ? Parent->GetComponentScale().GetAbs() : FVector::OneVector;
	Arc->Extent = Box.GetExtent() * Scale;
	Arc->Width = Thickness;
	Arc->TimeLeft = Duration > 0.0f ? Duration : -1.0f;
	// 줄기 굵기가 부모 크기를 따라 바뀌지 않게 크기는 물려받지 않습니다
	Arc->SetUsingAbsoluteScale(true);
	if (Parent)
	{
		Arc->SetupAttachment(Parent);
		Arc->SetRelativeLocation(Box.GetCenter());
		// 손에 든 아이템은 보는 사람에 따라 다른 메시로 그려지므로, 그 메시와 똑같은 사람에게만 보이게 합니다
		if (const UPrimitiveComponent* Shown = Cast<UPrimitiveComponent>(Parent))
		{
			Arc->SetOnlyOwnerSee(Shown->bOnlyOwnerSee);
			Arc->SetOwnerNoSee(Shown->bOwnerNoSee);
			Arc->FirstPersonPrimitiveType = Shown->FirstPersonPrimitiveType;
		}
	}
	else
	{
		Arc->SetWorldLocation(Box.GetCenter());
	}
	Arc->RegisterComponentWithWorld(World);

	Arc->Light = NewObject<UPointLightComponent>(Owner);
	Arc->Light->SetMobility(EComponentMobility::Movable);
	Arc->Light->SetIntensityUnits(ELightUnits::Unitless);
	Arc->Light->SetUseInverseSquaredFalloff(false);
	Arc->Light->LightFalloffExponent = 3.0f;
	Arc->Light->SetIntensity(0.0f);
	Arc->Light->SetLightColor(FLinearColor(0.35f, 0.6f, 1.0f));
	Arc->Light->SetAttenuationRadius(LightRadius);
	Arc->Light->SetCastShadows(false);
	Arc->Light->SetupAttachment(Arc);
	Arc->Light->RegisterComponentWithWorld(World);
	Arc->Reshape();
	return Arc;
}

void UElectricArcComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (TimeLeft >= 0.0f)
	{
		TimeLeft -= DeltaTime;
		if (TimeLeft <= 0.0f)
		{
			DestroyComponent();
			return;
		}
	}
	ShapeLeft -= DeltaTime;
	if (ShapeLeft <= 0.0f) Reshape();
}

void UElectricArcComponent::OnComponentDestroyed(bool bDestroyingHierarchy)
{
	if (Light) Light->DestroyComponent();
	Light = nullptr;
	Super::OnComponentDestroyed(bDestroyingHierarchy);
}

void UElectricArcComponent::Reshape()
{
	ShapeLeft = ShapeTime * FMath::FRandRange(0.6f, 1.6f);
	ClearInstances();
	if (FMath::FRand() < GapChance)
	{
		if (Light) Light->SetIntensity(0.0f);
		return;
	}

	TArray<FTransform> Pieces;
	const int32 Arcs = FMath::RandRange(FMath::Max(ArcCount / 2, 1), ArcCount);
	for (int32 i = 0; i < Arcs; ++i)
	{
		const FVector From = RandomPointOnBox();
		const FVector To = RandomPointOnBox();
		AddArc(From, To, Segments, Width, Pieces);
		// 가끔 옆으로 가는 가지가 하나 튀어나옵니다
		if (FMath::FRand() < 0.4f)
		{
			const FVector Fork = FMath::Lerp(From, To, FMath::FRandRange(0.3f, 0.7f));
			AddArc(Fork, Fork + FMath::VRand() * (To - From).Size() * 0.5f, FMath::Max(Segments / 2, 2), Width * 0.6f, Pieces);
		}
	}
	AddInstances(Pieces, false, false, false);
	if (Light) Light->SetIntensity(LightIntensity * FMath::FRandRange(0.35f, 1.0f));
}

void UElectricArcComponent::AddArc(const FVector& From, const FVector& To, int32 Pieces, float ArcWidth, TArray<FTransform>& OutPieces) const
{
	const float Length = (To - From).Size();
	if (Length < 0.5f) return;
	FVector Last = From;
	for (int32 i = 1; i <= Pieces; ++i)
	{
		const float Alpha = static_cast<float>(i) / Pieces;
		FVector Next = FMath::Lerp(From, To, Alpha);
		if (i < Pieces)
		{
			Next += FMath::VRand() * Length * Jaggedness * FMath::FRandRange(0.3f, 1.0f);
			// 물건 속을 뚫지 않고 겉을 타고 넘도록 가운데를 바깥으로 부풀립니다
			Next += Next.GetSafeNormal() * Extent.GetMin() * 0.7f * FMath::Sin(Alpha * PI);
		}
		const FVector Step = Next - Last;
		const float StepLength = Step.Size();
		if (StepLength > KINDA_SMALL_NUMBER)
			// 큐브 한 변이 100cm입니다
			OutPieces.Add(FTransform(Step.ToOrientationQuat(), (Last + Next) * 0.5f, FVector(StepLength + ArcWidth, ArcWidth, ArcWidth) / 100.0f));
		Last = Next;
	}
}

FVector UElectricArcComponent::RandomPointOnBox() const
{
	FVector Point(FMath::FRandRange(-Extent.X, Extent.X), FMath::FRandRange(-Extent.Y, Extent.Y), FMath::FRandRange(-Extent.Z, Extent.Z));
	const int32 Axis = FMath::RandRange(0, 2);
	Point[Axis] = (FMath::RandBool() ? 1.0f : -1.0f) * Extent[Axis];
	return Point;
}
