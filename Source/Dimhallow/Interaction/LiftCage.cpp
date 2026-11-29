#include "Interaction/LiftCage.h"
#include "Components/BoxComponent.h"
#include "GameFramework/Actor.h"

void FLiftCage::Create(AActor* Owner, USceneComponent* Parent)
{
	for (int32 Index = 0; Index < 4; ++Index)
	{
		UBoxComponent* Wall = Owner->CreateDefaultSubobject<UBoxComponent>(FName(TEXT("LiftCageWall"), Index + 1));
		Wall->SetupAttachment(Parent);
		Wall->SetUsingAbsoluteLocation(true);
		Wall->SetUsingAbsoluteRotation(true);
		Wall->SetUsingAbsoluteScale(true);
		// 사람(Pawn)만 막고, 시야·상호작용 선이나 다른 물체는 그대로 지나갑니다.
		Wall->SetCollisionObjectType(ECC_WorldDynamic);
		Wall->SetCollisionResponseToAllChannels(ECR_Ignore);
		Wall->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
		Wall->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Wall->SetCanEverAffectNavigation(false);
		Wall->CanCharacterStepUpOn = ECB_No;
		Wall->SetHiddenInGame(true);
		Walls.Add(Wall);
	}
}

void FLiftCage::Update(const FTransform& Platform, bool bClosed)
{
	if (Walls.Num() != 4) return;
	// 리프트 크기 배율은 무시하고 위치와 방향만 따릅니다.
	const FTransform Frame(Platform.GetRotation(), Platform.GetLocation());
	if (bClosed)
	{
		// 앞뒤(X)와 좌우(Y) 벽을 바닥 가장자리 바로 바깥에 세웁니다. 모서리가 비지 않게 두께만큼 길게 겹칩니다.
		const float Out = HalfWidth + Thickness * 0.5f;
		const float Half = HalfWidth + Thickness;
		const FVector Centres[4] = { { Out, 0, 0 }, { -Out, 0, 0 }, { 0, Out, 0 }, { 0, -Out, 0 } };
		for (int32 Index = 0; Index < 4; ++Index)
		{
			const bool bAlongY = Index < 2;
			Walls[Index]->SetBoxExtent(FVector(bAlongY ? Thickness * 0.5f : Half, bAlongY ? Half : Thickness * 0.5f, Height * 0.5f), false);
			Walls[Index]->SetWorldLocationAndRotation(Frame.TransformPosition(Centres[Index] + FVector(0, 0, Height * 0.5f)), Frame.GetRotation());
		}
	}
	if (bClosed == bIsClosed) return;
	bIsClosed = bClosed;
	for (UBoxComponent* Wall : Walls)
		if (Wall) Wall->SetCollisionEnabled(bClosed ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
}
