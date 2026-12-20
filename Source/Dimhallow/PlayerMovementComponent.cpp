#include "PlayerMovementComponent.h"
#include "DimhallowCharacter.h"

float UPlayerMovementComponent::GetMaxSpeed() const
{
	const ADimhallowCharacter* Player = Cast<ADimhallowCharacter>(GetOwner());
	if (Player)
	{
		if (!Player->CanMoveInCurrentState()) return 0.f;
		if (Player->IsDowned()) return Player->GetDownedMoveSpeed();
		const float Cling = Player->GetClingMoveSpeed();
		if (Cling >= 0.f) return FMath::Min(Cling, Super::GetMaxSpeed());
		const float Reading = Player->GetMapReadingMoveSpeed();
		if (Reading >= 0.f) return FMath::Min(Reading, Super::GetMaxSpeed());
		const float Dragging = Player->GetCorpseDragMoveSpeed();
		if (Dragging >= 0.f) return FMath::Min(Dragging, Super::GetMaxSpeed());
		const float Pushing = Player->GetCartPushMoveSpeed();
		if (Pushing >= 0.f) return FMath::Min(Pushing, Super::GetMaxSpeed());
		const float GrabDragging = Player->GetGrabDragMoveSpeed();
		if (GrabDragging >= 0.f) return FMath::Min(GrabDragging, Super::GetMaxSpeed());
		const float Using = Player->GetItemUseMoveSpeed();
		if (Using >= 0.f) return FMath::Min(Using, Super::GetMaxSpeed());
		const float CarryingTeammate = Player->GetTeammateCarryMoveSpeed();
		if (CarryingTeammate >= 0.f) return FMath::Min(CarryingTeammate, Super::GetMaxSpeed());
		const float Carry = Player->GetCarryMoveSpeed();
		if (Carry >= 0.f) return FMath::Min(Carry, Super::GetMaxSpeed());
	}
	return Super::GetMaxSpeed();
}
