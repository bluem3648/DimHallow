#include "Monster/NavScoutActor.h"
#include "NavigationInvokerComponent.h"

ANavScoutActor::ANavScoutActor()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = false;
	SetCanBeDamaged(false);
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Invoker = CreateDefaultSubobject<UNavigationInvokerComponent>(TEXT("Invoker"));
	Invoker->SetGenerationRadii(3000.0f, 4500.0f);
}
