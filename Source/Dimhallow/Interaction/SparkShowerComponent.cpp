#include "Interaction/SparkShowerComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

USparkShowerComponent::USparkShowerComponent()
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
}

USparkShowerComponent* USparkShowerComponent::Spawn(AActor* Owner, const FVector& Location, const FSparkShowerSettings& Settings)
{
	UWorld* World = Owner ? Owner->GetWorld() : nullptr;
	if (!World || World->GetNetMode() == NM_DedicatedServer) return nullptr;

	USparkShowerComponent* Shower = NewObject<USparkShowerComponent>(Owner);
	Shower->Settings = Settings;
	Shower->SetWorldLocation(Location);
	if (UMaterialInterface* Glowing = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Items/Materials/M_ElectricArc.M_ElectricArc")))
	{
		Shower->Material = UMaterialInstanceDynamic::Create(Glowing, Shower);
		Shower->Material->SetVectorParameterValue(TEXT("Color"), Settings.HotColor);
		Shower->Material->SetScalarParameterValue(TEXT("Glow"), Settings.Glow);
		Shower->SetMaterial(0, Shower->Material);
	}

	const int32 Count = FMath::RandRange(Settings.Count.X, FMath::Max(Settings.Count.X, Settings.Count.Y));
	for (int32 i = 0; i < Count; ++i)
	{
		// 사방으로 튀되 위로 솟는 것보다 옆과 아래로 쏟아지는 불꽃이 많습니다
		FVector Direction = FMath::VRand();
		Direction.Z = Direction.Z * 0.7f + 0.15f;
		const float Speed = FMath::FRandRange(Settings.Speed.X, Settings.Speed.Y);
		const float Life = FMath::FRandRange(Settings.Lifetime.X, Settings.Lifetime.Y);
		Shower->Sparks.Add({FVector::ZeroVector, Direction.GetSafeNormal() * Speed, 0.0f, Life});
	}
	Shower->RegisterComponentWithWorld(World);
	Shower->Redraw();
	return Shower;
}

void USparkShowerComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	float Oldest = 0.0f;
	for (int32 i = Sparks.Num() - 1; i >= 0; --i)
	{
		FSpark& Spark = Sparks[i];
		Spark.Age += DeltaTime;
		if (Spark.Age >= Spark.Life)
		{
			Sparks.RemoveAtSwap(i);
			continue;
		}
		// 공기에 조금씩 느려지면서 떨어집니다
		Spark.Velocity *= FMath::Exp(-1.5f * DeltaTime);
		Spark.Velocity.Z -= Settings.Gravity * DeltaTime;
		Spark.Position += Spark.Velocity * DeltaTime;
		Oldest = FMath::Max(Oldest, Spark.Age / Spark.Life);
	}
	if (Sparks.Num() == 0)
	{
		DestroyComponent();
		return;
	}
	// 갓 튄 불꽃은 희고 식으면서 붉어집니다
	if (Material) Material->SetVectorParameterValue(TEXT("Color"), FLinearColor::LerpUsingHSV(Settings.HotColor, Settings.CoolColor, FMath::Min(Oldest * 1.5f, 1.0f)));
	Redraw();
}

void USparkShowerComponent::Redraw()
{
	TArray<FTransform> Streaks;
	Streaks.Reserve(Sparks.Num());
	for (const FSpark& Spark : Sparks)
	{
		const float Speed = Spark.Velocity.Size();
		if (Speed < KINDA_SMALL_NUMBER) continue;
		// 빠를수록 길게 끌리고, 꺼질 때가 되면 가늘어집니다
		const float Length = FMath::Max(Speed * Settings.StreakTime, Settings.Width);
		const float Width = Settings.Width * (1.0f - Spark.Age / Spark.Life);
		const FVector Center = Spark.Position - Spark.Velocity / Speed * Length * 0.5f;
		// 큐브 한 변이 100cm입니다
		Streaks.Add(FTransform(Spark.Velocity.ToOrientationQuat(), Center, FVector(Length, Width, Width) / 100.0f));
	}
	ClearInstances();
	AddInstances(Streaks, false, false, false);
}
