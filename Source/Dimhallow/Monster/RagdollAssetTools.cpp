#include "Monster/RagdollAssetTools.h"
#include "PhysicsEngine/PhysicsAsset.h"
#include "PhysicsEngine/SkeletalBodySetup.h"
#include "PhysicsEngine/PhysicsConstraintTemplate.h"
#include "Engine/SkeletalMesh.h"
#if WITH_EDITOR
#include "PhysicsAssetUtils.h"
#endif

int32 URagdollAssetTools::DisableSelfCollision(UPhysicsAsset* PhysicsAsset)
{
	if (!PhysicsAsset) return 0;
	int32 Count = 0;
	const int32 Num = PhysicsAsset->SkeletalBodySetups.Num();
	// 몸 조각마다 다른 모든 조각과의 충돌을 끕니다. 땅과 벽에는 그대로 부딪힙니다
	for (int32 A = 0; A < Num; ++A)
		for (int32 B = A + 1; B < Num; ++B)
		{
			PhysicsAsset->DisableCollision(A, B);
			++Count;
		}
	PhysicsAsset->MarkPackageDirty();
	return Count;
}

TArray<FString> URagdollAssetTools::DescribeBodies(UPhysicsAsset* PhysicsAsset)
{
	TArray<FString> Lines;
	if (!PhysicsAsset) return Lines;
	for (const USkeletalBodySetup* Setup : PhysicsAsset->SkeletalBodySetups)
	{
		if (!Setup) continue;
		FString Line = Setup->BoneName.ToString();
		for (const FKSphylElem& Elem : Setup->AggGeom.SphylElems) Line += FString::Printf(TEXT(" capsule r%.2f l%.2f at %s"), Elem.Radius, Elem.Length, *Elem.Center.ToCompactString());
		for (const FKSphereElem& Elem : Setup->AggGeom.SphereElems) Line += FString::Printf(TEXT(" sphere r%.0f"), Elem.Radius);
		for (const FKBoxElem& Elem : Setup->AggGeom.BoxElems) Line += FString::Printf(TEXT(" box %.0fx%.0fx%.0f"), Elem.X, Elem.Y, Elem.Z);
		Line += FString::Printf(TEXT(" convex %d"), Setup->AggGeom.ConvexElems.Num());
		Lines.Add(Line);
	}
	return Lines;
}

int32 URagdollAssetTools::ClampBodyThickness(UPhysicsAsset* PhysicsAsset, float MaxRadius)
{
	if (!PhysicsAsset || MaxRadius <= 0.0f) return 0;
	int32 Count = 0;
	for (USkeletalBodySetup* Setup : PhysicsAsset->SkeletalBodySetups)
	{
		if (!Setup) continue;
		for (FKSphylElem& Elem : Setup->AggGeom.SphylElems)
			if (Elem.Radius > MaxRadius) { Elem.Radius = MaxRadius; ++Count; }
		for (FKSphereElem& Elem : Setup->AggGeom.SphereElems)
			if (Elem.Radius > MaxRadius) { Elem.Radius = MaxRadius; ++Count; }
		for (FKBoxElem& Elem : Setup->AggGeom.BoxElems)
		{
			// 상자는 가장 긴 변은 두고 나머지 두 변만 얇게 합니다
			float* Sides[3] = { &Elem.X, &Elem.Y, &Elem.Z };
			int32 Longest = 0;
			for (int32 Side = 1; Side < 3; ++Side) if (*Sides[Side] > *Sides[Longest]) Longest = Side;
			for (int32 Side = 0; Side < 3; ++Side)
				if (Side != Longest && *Sides[Side] > MaxRadius * 2.0f) { *Sides[Side] = MaxRadius * 2.0f; ++Count; }
		}
		Setup->InvalidatePhysicsData();
		Setup->CreatePhysicsMeshes();
	}
	PhysicsAsset->MarkPackageDirty();
	return Count;
}

namespace
{
	/** Where every bone of the mesh sits in its reference pose, relative to the mesh, with scale */
	TArray<FTransform> GetComponentSpacePose(const FReferenceSkeleton& RefSkeleton)
	{
		const TArray<FTransform>& Local = RefSkeleton.GetRefBonePose();
		TArray<FTransform> Out;
		Out.SetNum(Local.Num());
		for (int32 Bone = 0; Bone < Local.Num(); ++Bone)
		{
			const int32 Parent = RefSkeleton.GetParentIndex(Bone);
			Out[Bone] = Parent == INDEX_NONE ? Local[Bone] : Local[Bone] * Out[Parent];
		}
		return Out;
	}
}

TArray<FString> URagdollAssetTools::DescribeBones(USkeletalMesh* Mesh)
{
	TArray<FString> Lines;
	if (!Mesh) return Lines;
	const FReferenceSkeleton& RefSkeleton = Mesh->GetRefSkeleton();
	const TArray<FTransform> Pose = GetComponentSpacePose(RefSkeleton);
	for (int32 Bone = 0; Bone < Pose.Num(); ++Bone)
	{
		const int32 Parent = RefSkeleton.GetParentIndex(Bone);
		Lines.Add(FString::Printf(TEXT("%s < %s at %s scale %.2f"), *RefSkeleton.GetBoneName(Bone).ToString(),
			Parent == INDEX_NONE ? TEXT("-") : *RefSkeleton.GetBoneName(Parent).ToString(), *Pose[Bone].GetLocation().ToCompactString(), Pose[Bone].GetMaximumAxisScale()));
	}
	return Lines;
}

int32 URagdollAssetTools::BuildRagdoll(USkeletalMesh* Mesh, const TArray<FName>& Bones, const TArray<FName>& EndBones, const TArray<float>& RadiiCm, float SwingLimit, float TwistLimit)
{
#if WITH_EDITOR
	UPhysicsAsset* PhysicsAsset = Mesh ? Mesh->GetPhysicsAsset() : nullptr;
	if (!PhysicsAsset || Bones.Num() != EndBones.Num() || Bones.Num() != RadiiCm.Num()) return 0;
	const FReferenceSkeleton& RefSkeleton = Mesh->GetRefSkeleton();
	const TArray<FTransform> Pose = GetComponentSpacePose(RefSkeleton);

	// 자동으로 만든 몸 조각과 관절을 모두 지웁니다
	while (PhysicsAsset->SkeletalBodySetups.Num() > 0) FPhysicsAssetUtils::DestroyBody(PhysicsAsset, 0);
	while (PhysicsAsset->ConstraintSetup.Num() > 0) FPhysicsAssetUtils::DestroyConstraint(PhysicsAsset, 0);

	FPhysAssetCreateParams Params;
	int32 Made = 0;
	for (int32 Index = 0; Index < Bones.Num(); ++Index)
	{
		const int32 Bone = RefSkeleton.FindBoneIndex(Bones[Index]);
		if (Bone == INDEX_NONE) continue;
		const FTransform& At = Pose[Bone];
		const float Scale = FMath::Max(At.GetMaximumAxisScale(), KINDA_SMALL_NUMBER);
		const float Radius = RadiiCm[Index];

		FKSphylElem Capsule;
		const int32 End = EndBones[Index].IsNone() ? INDEX_NONE : RefSkeleton.FindBoneIndex(EndBones[Index]);
		if (End != INDEX_NONE)
		{
			// 이 뼈에서 끝 뼈까지 실제 cm로 재서, 뼈의 크기 배율만큼 나눠 뼈 공간에 놓습니다
			const FVector From = At.GetLocation();
			const FVector To = Pose[End].GetLocation();
			const float Length = FVector::Dist(From, To);
			const FVector Axis = At.InverseTransformVectorNoScale(To - From).GetSafeNormal();
			Capsule.Center = At.InverseTransformPosition((From + To) * 0.5f);
			Capsule.Rotation = FRotationMatrix::MakeFromZ(Axis).Rotator();
			Capsule.Radius = Radius / Scale;
			Capsule.Length = FMath::Max(Length - Radius * 2.0f, 1.0f) / Scale;
		}
		else
		{
			Capsule.Center = FVector::ZeroVector;
			Capsule.Radius = Radius / Scale;
			Capsule.Length = 0.01f;
		}
		const int32 BodyIndex = FPhysicsAssetUtils::CreateNewBody(PhysicsAsset, Bones[Index], Params);
		if (!PhysicsAsset->SkeletalBodySetups.IsValidIndex(BodyIndex)) continue;
		USkeletalBodySetup* Setup = PhysicsAsset->SkeletalBodySetups[BodyIndex];
		Setup->AggGeom.EmptyElements();
		Setup->AggGeom.SphylElems.Add(Capsule);
		Setup->PhysicsType = PhysType_Default;
		Setup->InvalidatePhysicsData();
		Setup->CreatePhysicsMeshes();
		++Made;
	}

	// 각 몸 조각은 목록에 있는 가장 가까운 조상 조각에 관절로 매답니다
	for (int32 Index = 0; Index < Bones.Num(); ++Index)
	{
		int32 Bone = RefSkeleton.FindBoneIndex(Bones[Index]);
		if (Bone == INDEX_NONE || PhysicsAsset->FindBodyIndex(Bones[Index]) == INDEX_NONE) continue;
		FName ParentBody = NAME_None;
		for (int32 Up = RefSkeleton.GetParentIndex(Bone); Up != INDEX_NONE; Up = RefSkeleton.GetParentIndex(Up))
			if (PhysicsAsset->FindBodyIndex(RefSkeleton.GetBoneName(Up)) != INDEX_NONE) { ParentBody = RefSkeleton.GetBoneName(Up); break; }
		if (ParentBody.IsNone()) continue;
		const int32 ConstraintIndex = FPhysicsAssetUtils::CreateNewConstraint(PhysicsAsset, Bones[Index]);
		UPhysicsConstraintTemplate* Joint = PhysicsAsset->ConstraintSetup[ConstraintIndex];
		FConstraintInstance& Instance = Joint->DefaultInstance;
		Instance.ConstraintBone1 = Bones[Index];
		Instance.ConstraintBone2 = ParentBody;
		// 엔진 기본 계산(SnapTransformsToDefault)은 이 뼈대에서 관절을 한 점으로 모아 몸이 무너집니다. 뼈대 자세에서 직접 계산합니다
		// 관절 자리는 부모 뼈 공간 단위(배율로 나눈 값)로 넣고, 물리가 몸 조각 배율을 곱해 실제 거리로 씁니다
		FTransform Relative = Pose[Bone].GetRelativeTransform(Pose[RefSkeleton.FindBoneIndex(ParentBody)]);
		Relative.SetScale3D(FVector::OneVector);
		Instance.SetRefFrame(EConstraintFrame::Frame1, FTransform::Identity);
		Instance.SetRefFrame(EConstraintFrame::Frame2, Relative);
		Instance.SetAngularSwing1Limit(EAngularConstraintMotion::ACM_Limited, SwingLimit);
		Instance.SetAngularSwing2Limit(EAngularConstraintMotion::ACM_Limited, SwingLimit);
		Instance.SetAngularTwistLimit(EAngularConstraintMotion::ACM_Limited, TwistLimit);
		Instance.SetLinearXLimit(ELinearConstraintMotion::LCM_Locked, 0.0f);
		Instance.SetLinearYLimit(ELinearConstraintMotion::LCM_Locked, 0.0f);
		Instance.SetLinearZLimit(ELinearConstraintMotion::LCM_Locked, 0.0f);
		Joint->SetDefaultProfile(Instance);
	}
	PhysicsAsset->UpdateBodySetupIndexMap();
	PhysicsAsset->UpdateBoundsBodiesArray();
	PhysicsAsset->MarkPackageDirty();
	return Made;
#else
	return 0;
#endif
}
