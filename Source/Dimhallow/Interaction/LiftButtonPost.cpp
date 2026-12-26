// Copyright Epic Games, Inc. All Rights Reserved.

#include "Interaction/LiftButtonPost.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/HitResult.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "UObject/ConstructorHelpers.h"

UStaticMeshComponent* LiftButtonPost::Create(AActor* Owner, USceneComponent* Parent)
{
	UStaticMeshComponent* Post = Owner->CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ButtonPost"));
	Post->SetupAttachment(Parent);
	// 리프트와 따로 바닥에 서 있으므로 액터를 따라가지 않습니다
	Post->SetUsingAbsoluteLocation(true);
	Post->SetUsingAbsoluteRotation(true);
	Post->SetUsingAbsoluteScale(true);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> PostMesh(TEXT("/Game/MapGen/Modules/Shelter/Meshes/SM_Shelter_LiftButtonPost.SM_Shelter_LiftButtonPost"));
	if (PostMesh.Succeeded()) Post->SetStaticMesh(PostMesh.Object);
	// 몸은 막지만 시선은 통과시킵니다. 기둥을 봐도 버튼이나 발판을 겨눈 것으로 치지 않게 하고, 카메라도 걸리지 않게 합니다
	Post->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
	Post->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
	Post->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	Post->SetCanEverAffectNavigation(false);
	Post->SetVisibility(false);
	return Post;
}

FTransform LiftButtonPost::FindStand(const UWorld* World, const FTransform& Lift, const FVector& Offset, float Yaw, const TArray<const AActor*>& Ignore)
{
	const FQuat Rotation = Lift.GetRotation() * FRotator(0.0f, Yaw, 0.0f).Quaternion();
	FVector At = Lift.TransformPosition(Offset);
	if (World)
	{
		// 발판 높이보다 조금 위에서 아래로 바닥(고정 물체)을 찾습니다. 리프트 자체는 건너뛰고, 그 자리에 선 사람이나 물건은 보지 않습니다
		FCollisionQueryParams Params(SCENE_QUERY_STAT(LiftButtonPostFloor), false);
		for (const AActor* Actor : Ignore) if (Actor) Params.AddIgnoredActor(Actor);
		// 시작점이 이미 안에 들어가 있는 큰 충돌(바닥 아래 땅, 막는 볼륨 등)은 바닥이 아니므로 건너뛰고, 그 아래 처음 닿는 면에 세웁니다
		TArray<FHitResult> Hits;
		World->LineTraceMultiByObjectType(Hits, At + FVector(0.0f, 0.0f, 60.0f), At - FVector(0.0f, 0.0f, 300.0f), FCollisionObjectQueryParams(ECC_WorldStatic), Params);
		for (const FHitResult& Hit : Hits)
			if (!Hit.bStartPenetrating)
			{
				At.Z = Hit.ImpactPoint.Z;
				break;
			}
	}
	return FTransform(Rotation, At);
}
