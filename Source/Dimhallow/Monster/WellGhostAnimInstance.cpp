// Copyright Epic Games, Inc. All Rights Reserved.

#include "WellGhostAnimInstance.h"
#include "Animation/AnimNodeBase.h"
#include "Components/SkeletalMeshComponent.h"

UWellGhostAnimInstance::UWellGhostAnimInstance(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
}

FAnimInstanceProxy* UWellGhostAnimInstance::CreateAnimInstanceProxy()
{
	return new FWellGhostAnimProxy(this);
}

void FWellGhostAnimProxy::PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds)
{
	FAnimSingleNodeInstanceProxy::PreUpdate(InAnimInstance, DeltaSeconds);

	Turns.Reset();
	const UWellGhostAnimInstance* Instance = Cast<UWellGhostAnimInstance>(InAnimInstance);
	const USkeletalMeshComponent* Mesh = Instance ? Instance->GetSkelMeshComponent() : nullptr;
	if (!Mesh || FMath::IsNearlyZero(Instance->HeadRoll)) return;

	// 얼굴이 보는 쪽(머리 뼈에서 얼굴 앞 뼈)을 축으로 목과 머리를 나눠 옆으로 꺾습니다
	static const FName HeadBone(TEXT("Head")), HeadFront(TEXT("headfront")), NeckBone(TEXT("neck"));
	const int32 Head = Mesh->GetBoneIndex(HeadBone);
	const int32 Front = Mesh->GetBoneIndex(HeadFront);
	if (Head == INDEX_NONE || Front == INDEX_NONE) return;
	const FVector Forward = (Mesh->GetBoneLocation(HeadFront) - Mesh->GetBoneLocation(HeadBone)).GetSafeNormal();
	if (Forward.IsNearlyZero()) return;

	const int32 Neck = Mesh->GetBoneIndex(NeckBone);
	const float NeckShare = Neck != INDEX_NONE ? FMath::Clamp(Instance->NeckShare, 0.0f, 1.0f) : 0.0f;
	auto AddTurn = [&](int32 Index, float Degrees)
	{
		if (Index == INDEX_NONE || FMath::IsNearlyZero(Degrees)) return;
		const FVector LocalAxis = Mesh->GetBoneTransform(Index).InverseTransformVectorNoScale(Forward).GetSafeNormal();
		if (LocalAxis.IsNearlyZero()) return;
		Turns.Add({ Index, FQuat(LocalAxis, FMath::DegreesToRadians(Degrees)) });
	};
	AddTurn(Neck, Instance->HeadRoll * NeckShare);
	AddTurn(Head, Instance->HeadRoll * (1.0f - NeckShare));
}

bool FWellGhostAnimProxy::Evaluate(FPoseContext& Output)
{
	const bool bResult = FAnimSingleNodeInstanceProxy::Evaluate(Output);
	const FBoneContainer& Bones = Output.Pose.GetBoneContainer();
	for (const FWellGhostBoneTurn& Turn : Turns)
	{
		const FCompactPoseBoneIndex Index = Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(Turn.MeshIndex));
		if (!Index.IsValid()) continue;
		FTransform& Local = Output.Pose[Index];
		Local.SetRotation((Local.GetRotation() * Turn.Rotation).GetNormalized());
	}
	return bResult;
}
