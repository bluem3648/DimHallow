// Copyright Epic Games, Inc. All Rights Reserved.

#include "MapGen/GroundCutSubsystem.h"
#include "gogameso.h"
#include "EngineUtils.h"
#include "Engine/World.h"
#include "LandscapeProxy.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/UObjectIterator.h"

UGroundCutSubsystem* UGroundCutSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UGroundCutSubsystem>() : nullptr;
}

void UGroundCutSubsystem::AddCut(const UObject* Owner, const FTransform& Center, const FVector2D& HalfSize)
{
	FCut& Cut = Cuts.AddDefaulted_GetRef();
	Cut.Owner = Owner;
	Cut.Center = FVector2D(Center.GetLocation());
	Cut.Axis = FVector2D(Center.GetRotation().GetForwardVector()).GetSafeNormal();
	if (Cut.Axis.IsNearlyZero()) Cut.Axis = FVector2D(1.0, 0.0);
	Cut.HalfSize = HalfSize;
	UE_LOG(Loggogameso, Log, TEXT("[GroundCut] %s cuts %.0f x %.0f cm at (%.0f, %.0f), facing (%.2f, %.2f)"), *GetNameSafe(Owner),
		HalfSize.X * 2.0, HalfSize.Y * 2.0, Cut.Center.X, Cut.Center.Y, Cut.Axis.X, Cut.Axis.Y);
	Apply();
}

void UGroundCutSubsystem::RemoveCuts(const UObject* Owner)
{
	if (Cuts.RemoveAll([Owner](const FCut& Cut) { return Cut.Owner.Get() == Owner || !Cut.Owner.IsValid(); }) > 0) Apply();
}

TArray<AActor*> UGroundCutSubsystem::GetGroundActors() const
{
	TArray<AActor*> Ground;
	for (TActorIterator<ALandscapeProxy> It(GetWorld()); It; ++It) Ground.Add(*It);
	if (Ground.Num() == 0) return Ground;
	for (const UMaterialInstanceDynamic* Material : GroundMeshMaterials)
	{
		const UPrimitiveComponent* Mesh = Material ? Cast<UPrimitiveComponent>(Material->GetOuter()) : nullptr;
		if (Mesh && Mesh->GetOwner()) Ground.AddUnique(Mesh->GetOwner());
	}
	return Ground;
}

void UGroundCutSubsystem::Apply()
{
	// 데디케이티드 서버는 지형을 그리지 않습니다.
	if (GetWorld()->GetNetMode() == NM_DedicatedServer) return;

	// 다른 칸 안에 통째로 들어가는 칸(쉘터 안의 판매 리프트 등)은 칸을 차지하지 않게 뺍니다.
	auto Inside = [](const FCut& Small, const FCut& Big)
	{
		const FVector2D Side(-Small.Axis.Y, Small.Axis.X);
		for (const FVector2D Corner : { FVector2D(1, 1), FVector2D(1, -1), FVector2D(-1, 1), FVector2D(-1, -1) })
		{
			const FVector2D Point = Small.Center + Small.Axis * (Corner.X * Small.HalfSize.X) + Side * (Corner.Y * Small.HalfSize.Y);
			const FVector2D Offset = Point - Big.Center;
			const FVector2D Local(FVector2D::DotProduct(Offset, Big.Axis), FVector2D::DotProduct(Offset, FVector2D(-Big.Axis.Y, Big.Axis.X)));
			if (FMath::Abs(Local.X) > Big.HalfSize.X || FMath::Abs(Local.Y) > Big.HalfSize.Y) return false;
		}
		return true;
	};
	TArray<FCut> Used;
	for (int32 Index = 0; Index < Cuts.Num(); ++Index)
	{
		bool bCovered = false;
		for (int32 Other = 0; Other < Cuts.Num() && !bCovered; ++Other)
			bCovered = Other != Index && Inside(Cuts[Index], Cuts[Other]) && (!Inside(Cuts[Other], Cuts[Index]) || Other < Index);
		if (!bCovered) Used.Add(Cuts[Index]);
	}
	if (Used.Num() > MaxCuts)
		UE_LOG(Loggogameso, Warning, TEXT("[GroundCut] %d areas but the terrain material reads only %d; the rest keep their ground"), Used.Num(), MaxCuts);

	// 지형 밑에는 같은 땅 재질을 쓰는 평면(Ground_Placeholder, z −10cm)이 깔려 있어서, 지형만 파면 그 평면이 구멍 속에 보였습니다.
	// 땅 재질(MI_Ground_Main)을 쓰는 메시도 찾아 같은 값을 넣은 동적 재질로 바꿉니다.
	UMaterialInterface* GroundMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/MapGen/Materials/Instances/MI_Ground_Main.MI_Ground_Main"));
	if (GroundMaterial && GroundMeshMaterials.Num() == 0)
	{
		for (TObjectIterator<UStaticMeshComponent> It; It; ++It)
		{
			if (It->GetWorld() != GetWorld() || It->IsTemplate()) continue;
			for (int32 Slot = 0; Slot < It->GetNumMaterials(); ++Slot)
				if (It->GetMaterial(Slot) == GroundMaterial)
					GroundMeshMaterials.Add(It->CreateDynamicMaterialInstance(Slot, GroundMaterial));
		}
		UE_LOG(Loggogameso, Log, TEXT("[GroundCut] %d plain ground mesh material(s) cut along with the terrain"), GroundMeshMaterials.Num());
	}

	// 지형 재질은 칸마다 A(가운데 x, y와 방향 cos, sin)와 B(반폭 x, y, 쓰는지)를 읽습니다. 안 쓰는 칸은 B.a를 0으로 둡니다.
	for (int32 Index = 0; Index < MaxCuts; ++Index)
	{
		const bool bUsed = Used.IsValidIndex(Index);
		const FCut Cut = bUsed ? Used[Index] : FCut();
		const FName NameA(*FString::Printf(TEXT("GroundCut%dA"), Index));
		const FName NameB(*FString::Printf(TEXT("GroundCut%dB"), Index));
		const FLinearColor ValueA(Cut.Center.X, Cut.Center.Y, Cut.Axis.X, Cut.Axis.Y);
		const FLinearColor ValueB(Cut.HalfSize.X, Cut.HalfSize.Y, 0.0f, bUsed ? 1.0f : 0.0f);
		for (TActorIterator<ALandscapeProxy> It(GetWorld()); It; ++It)
		{
			It->SetLandscapeMaterialVectorParameterValue(NameA, ValueA);
			It->SetLandscapeMaterialVectorParameterValue(NameB, ValueB);
		}
		for (UMaterialInstanceDynamic* Material : GroundMeshMaterials)
		{
			if (!Material) continue;
			Material->SetVectorParameterValue(NameA, ValueA);
			Material->SetVectorParameterValue(NameB, ValueB);
		}
	}
	UE_LOG(Loggogameso, Log, TEXT("[GroundCut] %d area(s) of ground dug away (%d asked for)"), FMath::Min(Used.Num(), MaxCuts), Cuts.Num());
}
