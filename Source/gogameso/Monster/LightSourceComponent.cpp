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
	if ((!bShowDebug && CVarShowLightSources.GetValueOnGameThread() == 0) || !IsLightOn())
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
