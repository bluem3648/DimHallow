#include "PlayerMovementComponent.h"
#include "gogamesoCharacter.h"

float UPlayerMovementComponent::GetMaxSpeed() const
{
	const AgogamesoCharacter* Player = Cast<AgogamesoCharacter>(GetOwner());
	if (Player)
	{
		if (!Player->CanMoveInCurrentState()) return 0.f;
		if (Player->IsDowned()) return Player->GetDownedMoveSpeed();
		const float Cling = Player->GetClingMoveSpeed();
		if (Cling >= 0.f) return FMath::Min(Cling, Super::GetMaxSpeed());
		const float Reading = Player->GetMapReadingMoveSpeed();
		if (Reading >= 0.f) return FMath::Min(Reading, Super::GetMaxSpeed());
		const float Carry = Player->GetCarryMoveSpeed();
		if (Carry >= 0.f) return FMath::Min(Carry, Super::GetMaxSpeed());
	}
	return Super::GetMaxSpeed();
}
