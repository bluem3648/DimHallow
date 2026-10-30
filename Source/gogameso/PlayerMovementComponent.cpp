#include "PlayerMovementComponent.h"
#include "gogamesoCharacter.h"

float UPlayerMovementComponent::GetMaxSpeed() const
{
	const AgogamesoCharacter* Player = Cast<AgogamesoCharacter>(GetOwner());
	if (Player)
	{
		if (!Player->CanMoveInCurrentState()) return 0.f;
		if (Player->IsDowned()) return Player->GetDownedMoveSpeed();
	}
	return Super::GetMaxSpeed();
}
