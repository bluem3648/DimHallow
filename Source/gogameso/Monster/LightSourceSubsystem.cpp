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
