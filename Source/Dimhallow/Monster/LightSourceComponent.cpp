#include "Monster/LightSourceComponent.h"
#include "Monster/LightSourceSubsystem.h"
#include "Components/LocalLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/RectLightComponent.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "HAL/IConsoleManager.h"
#include "DrawDebugHelpers.h"

static TAutoConsoleVariable<int32> CVarShowLightSources(
	TEXT("Monster.ShowLightSources"),
	0,
	TEXT("If 1, draws the range in which monsters perceive each light source."));

ULightSourceComponent::ULightSourceComponent()
{
	// only ticks to draw debug info
	PrimaryComponentTick.bCanEverTick = true;
}

void ULightSourceComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

#if ENABLE_DRAW_DEBUG
	// Tick은 디버그 모양을 그리는 데만 씁니다. 그리지 않을 때는 0.5초마다 켜졌는지만 봅니다
	const bool bDrawing = (bShowDebug || CVarShowLightSources.GetValueOnGameThread() != 0) && IsLightOn();
	const float WantedInterval = bDrawing ? 0.0f : 0.5f;
	if (GetComponentTickInterval() != WantedInterval) SetComponentTickInterval(WantedInterval);
	if (!bDrawing)
	{
		return;
	}

	// draw exactly the shape IsPointLit tests against
	float HalfAngle = 0.0f;

	if (GetConeHalfAngle(HalfAngle) && HalfAngle < 90.0f)
	{
		const float ConeAngle = FMath::DegreesToRadians(HalfAngle);
		DrawDebugCone(GetWorld(), GetSourceLocation(), GetSourceDirection(), GetLightRadius(), ConeAngle, ConeAngle, 16, FColor::Yellow, false, -1.0f, 0, 1.0f);
	}
	else
	{
		DrawDebugSphere(GetWorld(), GetSourceLocation(), GetLightRadius(), 16, FColor::Yellow, false, -1.0f, 0, 1.0f);
	}
#else
	// 디버그 표시가 없는 빌드에서는 할 일이 없습니다
	SetComponentTickEnabled(false);
#endif
}

void ULightSourceComponent::BeginPlay()
{
	Super::BeginPlay();

	// find the light to read from. Directional and sky lights are not local lights, so they never match
	TInlineComponentArray<ULocalLightComponent*> Lights(GetOwner());
	for (ULocalLightComponent* Light : Lights)
	{
		if (TargetLightName.IsNone() || Light->GetFName() == TargetLightName)
		{
			TargetLight = Light;
			break;
		}
	}

	if (ULightSourceSubsystem* Subsystem = GetWorld()->GetSubsystem<ULightSourceSubsystem>())
	{
		Subsystem->RegisterLightSource(this);
	}
}

void ULightSourceComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (ULightSourceSubsystem* Subsystem = GetWorld()->GetSubsystem<ULightSourceSubsystem>())
	{
		Subsystem->UnregisterLightSource(this);
	}

	Super::EndPlay(EndPlayReason);
}

bool ULightSourceComponent::IsLightOn() const
{
	if (!bEnabled)
	{
		return false;
	}

	if (const ULocalLightComponent* Light = TargetLight.Get())
	{
		return Light->IsVisible() && Light->Intensity > 0.0f;
	}

	return true;
}

FVector ULightSourceComponent::GetSourceLocation() const
{
	if (const ULocalLightComponent* Light = TargetLight.Get())
	{
		return Light->GetComponentLocation();
	}

	return GetOwner()->GetActorLocation();
}

FVector ULightSourceComponent::GetSourceDirection() const
{
	if (const ULocalLightComponent* Light = TargetLight.Get())
	{
		return Light->GetForwardVector();
	}

	return GetOwner()->GetActorForwardVector();
}

float ULightSourceComponent::GetLightRadius() const
{
	const ULocalLightComponent* Light = TargetLight.Get();

	return (bOverrideRange || !Light) ? ManualRadius : Light->AttenuationRadius;
}

bool ULightSourceComponent::GetConeHalfAngle(float& OutHalfAngle) const
{
	if (bManualCone)
	{
		OutHalfAngle = ManualConeHalfAngle;
		return true;
	}

	const ULocalLightComponent* Light = TargetLight.Get();

	if (const USpotLightComponent* Spot = Cast<USpotLightComponent>(Light))
	{
		OutHalfAngle = Spot->OuterConeAngle;
		return true;
	}

	// rect lights only emit in front of them
	if (Cast<URectLightComponent>(Light))
	{
		OutHalfAngle = 90.0f;
		return true;
	}

	return false;
}

bool ULightSourceComponent::IsPointLit(const FVector& Point, const AActor* IgnoreActor) const
{
	if (!IsLightOn())
	{
		return false;
	}

	// is the point in range?
	const FVector Source = GetSourceLocation();
	const FVector ToPoint = Point - Source;

	if (ToPoint.SizeSquared() > FMath::Square(GetLightRadius()))
	{
		return false;
	}

	// is the point inside the cone?
	float HalfAngle = 0.0f;

	if (GetConeHalfAngle(HalfAngle))
	{
		const float MinDot = FMath::Cos(FMath::DegreesToRadians(HalfAngle));

		if (FVector::DotProduct(GetSourceDirection(), ToPoint.GetSafeNormal()) < MinDot)
		{
			return false;
		}
	}

	// is there an obstacle in the way?
	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(LightSourceOcclusion), false);
	QueryParams.AddIgnoredActor(GetOwner());

	if (IgnoreActor)
	{
		QueryParams.AddIgnoredActor(IgnoreActor);
	}

	return !GetWorld()->LineTraceTestByChannel(Source, Point, OcclusionChannel, QueryParams);
}

const TArray<FVector>& ULightSourceComponent::GetGlowPoints() const
{
	const FVector Source = GetSourceLocation();
	const FVector Direction = GetSourceDirection();
	// 빛이 거의 그대로면 지난번 지점을 씁니다. 손전등처럼 움직이면 다시 구합니다.
	if (FVector::DistSquared(Source, GlowPointsOrigin) < FMath::Square(30.0f) && FVector::DotProduct(Direction, GlowPointsDirection) > 0.98f) return GlowPoints;
	GlowPointsOrigin = Source;
	GlowPointsDirection = Direction;
	GlowPoints.Reset();
	const float Reach = FMath::Min(GlowSampleDistance, GetLightRadius());
	if (Reach <= 0.0f || !GetWorld()) return GlowPoints;

	// 빛이 나가는 방향들로 선을 쏴서, 처음 닿는 곳(또는 그 거리 끝)을 빛이 비추는 지점으로 씁니다.
	// 원뿔 빛은 원뿔 안쪽만, 둥근 빛은 사방(아래쪽을 조금 더)으로 쏩니다.
	float HalfAngle = 0.0f;
	const bool bCone = GetConeHalfAngle(HalfAngle) && HalfAngle < 90.0f;
	TArray<FVector> Directions;
	if (bCone)
	{
		const FQuat Frame = Direction.ToOrientationQuat();
		const float Spread = FMath::DegreesToRadians(HalfAngle * 0.8f);
		Directions.Add(Direction);
		for (int32 i = 0; i < 8; ++i)
		{
			const float Around = 2.0f * PI * i / 8;
			Directions.Add(Frame.RotateVector(FVector(FMath::Cos(Spread), FMath::Sin(Spread) * FMath::Cos(Around), FMath::Sin(Spread) * FMath::Sin(Around))));
		}
	}
	else
	{
		for (const float Pitch : { -60.0f, -20.0f, 20.0f })
			for (int32 i = 0; i < 6; ++i)
				Directions.Add(FRotator(Pitch, i * 60.0f + (Pitch > 0.0f ? 30.0f : 0.0f), 0.0f).Vector());
		Directions.Add(FVector::DownVector);
		Directions.Add(FVector::UpVector);
	}

	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(LightSourceGlow), false);
	QueryParams.AddIgnoredActor(GetOwner());
	for (const FVector& Dir : Directions)
	{
		FHitResult Hit;
		const FVector End = Source + Dir * Reach;
		// 표면에서 조금 띄워서, 괴물이 그 지점을 볼 때 표면 자체에 걸리지 않게 합니다.
		GlowPoints.Add(GetWorld()->LineTraceSingleByChannel(Hit, Source, End, OcclusionChannel, QueryParams) ? Hit.ImpactPoint + Hit.ImpactNormal * 15.0f : End);
	}
	return GlowPoints;
}

bool ULightSourceComponent::IsActorLit(const AActor* Actor) const
{
	if (!Actor || !IsLightOn())
	{
		return false;
	}

	// test the middle, top and bottom of the actor's body
	float Radius = 0.0f;
	float HalfHeight = 0.0f;
	Actor->GetSimpleCollisionCylinder(Radius, HalfHeight);

	const FVector Center = Actor->GetActorLocation();
	const FVector Offset(0.0f, 0.0f, HalfHeight * 0.8f);

	return IsPointLit(Center, Actor) || IsPointLit(Center + Offset, Actor) || IsPointLit(Center - Offset, Actor);
}
