#include "Monster/RagdollAssetTools.h"
#include "PhysicsEngine/PhysicsAsset.h"
#include "PhysicsEngine/SkeletalBodySetup.h"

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
