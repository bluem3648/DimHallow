// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "GroundCutSubsystem.generated.h"

/**
 *  Stops the map's terrain from being drawn inside chosen rectangles, as if the ground had been dug away there.
 *  The shelter is built on the ground rather than in a pit, so the terrain ran through its floor (flickering) and over its lift shaft.
 *  Anything that needs the ground gone adds a rectangle; the terrain material (M_MapGen_Ground, switch UseGroundCut) skips those pixels.
 *  Only drawing is affected: the terrain's collision stays, so whatever must fall through turns it off for itself
 */
UCLASS()
class DIMHALLOW_API UGroundCutSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:

	/** Most rectangles the terrain material reads (GroundCut0A..GroundCut9B in M_MapGen_Ground). Extra ones are ignored with a warning */
	static constexpr int32 MaxCuts = 10;

	/** Finds the subsystem of the world the object lives in */
	static UGroundCutSubsystem* Get(const UObject* WorldContext);

	/** Cuts the ground inside a rectangle centred on Center (only its location and yaw count) that reaches HalfSize either way along its own axes */
	void AddCut(const UObject* Owner, const FTransform& Center, const FVector2D& HalfSize);

	/** Puts back the ground the owner cut */
	void RemoveCuts(const UObject* Owner);

	/**
	 *  Everything that is ground under the cuts: the terrain and the plain meshes laid with the ground material.
	 *  Things that must fall through a cut ignore their collision. Empty where there is no terrain, as in the module preview levels
	 */
	TArray<AActor*> GetGroundActors() const;

private:

	/** One rectangle of dug-away ground */
	struct FCut
	{
		TWeakObjectPtr<const UObject> Owner;
		FVector2D Center = FVector2D::ZeroVector;
		FVector2D Axis = FVector2D(1.0, 0.0);
		FVector2D HalfSize = FVector2D::ZeroVector;
	};

	/** Every rectangle in place */
	TArray<FCut> Cuts;

	/** Copies of the ground material on plain meshes that use it, such as the flat ground laid under the terrain, so they are cut too */
	UPROPERTY()
	TArray<TObjectPtr<class UMaterialInstanceDynamic>> GroundMeshMaterials;

	/** Sends the rectangles to every terrain in the world */
	void Apply();
};
