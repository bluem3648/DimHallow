#include "Monster/LightSourceSubsystem.h"
#include "Monster/LightSourceComponent.h"
#include "GameFramework/Actor.h"

void ULightSourceSubsystem::RegisterLightSource(ULightSourceComponent* LightSource)
{
	LightSources.AddUnique(LightSource);
}

void ULightSourceSubsystem::UnregisterLightSource(ULightSourceComponent* LightSource)
{
	LightSources.Remove(LightSource);
}

ULightSourceComponent* ULightSourceSubsystem::FindLightShiningOn(const AActor* Actor) const
{
	if (!Actor)
	{
		return nullptr;
	}

	ULightSourceComponent* Closest = nullptr;
	float ClosestDistSq = TNumericLimits<float>::Max();

	for (const TWeakObjectPtr<ULightSourceComponent>& WeakSource : LightSources)
	{
		ULightSourceComponent* Source = WeakSource.Get();

		if (!Source || !Source->IsActorLit(Actor))
		{
			continue;
		}

		const float DistSq = FVector::DistSquared(Source->GetSourceLocation(), Actor->GetActorLocation());

		if (DistSq < ClosestDistSq)
		{
			ClosestDistSq = DistSq;
			Closest = Source;
		}
	}

	return Closest;
}

bool ULightSourceSubsystem::IsPointLit(const FVector& Point, const AActor* IgnoreActor) const
{
	for (const TWeakObjectPtr<ULightSourceComponent>& WeakSource : LightSources)
	{
		const ULightSourceComponent* Source = WeakSource.Get();

		if (Source && Source->IsPointLit(Point, IgnoreActor))
		{
			return true;
		}
	}

	return false;
}
