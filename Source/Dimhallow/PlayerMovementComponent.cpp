#include "PlayerMovementComponent.h"
#include "DimhallowCharacter.h"
#include "Interaction/ShoppingCartActor.h"
#include "Items/ItemBase.h"

void UPlayerMovementComponent::ApplyRepulsionForce(float DeltaSeconds)
{
	// 엔진 기본 힘은 물건 무게를 따지지 않아, 몸 근처에 있기만 해도 멀리 밀려납니다. 물건은 아이템이 정한 발차기만큼만 움직입니다
	if (UpdatedPrimitive)
	{
		for (const FOverlapInfo& Overlap : UpdatedPrimitive->GetOverlapInfos())
		{
			if (Cast<AItemBase>(Overlap.OverlapInfo.GetActor())) return;
		}
	}
	Super::ApplyRepulsionForce(DeltaSeconds);
}

void UPlayerMovementComponent::CapsuleTouched(UPrimitiveComponent* OverlappedComp, AActor* Other, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	if (Cast<AItemBase>(Other)) return;
	Super::CapsuleTouched(OverlappedComp, Other, OtherComp, OtherBodyIndex, bFromSweep, SweepResult);
}

void UPlayerMovementComponent::ApplyImpactPhysicsForces(const FHitResult& Impact, const FVector& ImpactAcceleration, const FVector& ImpactVelocity)
{
	// 엔진 기본 힘은 무게를 따지지 않아 카트가 튕겨 나갑니다. 카트는 스스로 정한 만큼만 밀립니다
	if (AShoppingCartActor* Cart = Cast<AShoppingCartActor>(Impact.GetActor()))
	{
		Cart->NudgeByBody(-Impact.ImpactNormal);
		return;
	}
	if (Cast<AItemBase>(Impact.GetActor())) return;
	Super::ApplyImpactPhysicsForces(Impact, ImpactAcceleration, ImpactVelocity);
}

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
