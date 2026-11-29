// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "MonsterSafeZone.generated.h"

class UBillboardComponent;
class UBoxComponent;
class UNavModifierComponent;
class UTextRenderComponent;

/**
 *  Box inside a module level that monsters stay out of, used by the shelter module.
 *  Whoever is inside the box is hidden from every monster: they are not seen, the light they carry is ignored
 *  and the noise they make is not heard. The box is also marked as not walkable, so no monster paths into it.
 *  Players and items are not blocked in any way. The box is drawn in the editor only
 */
UCLASS()
class DIMHALLOW_API AMonsterSafeZone : public AActor
{
	GENERATED_BODY()

	/** The safe volume. Drawn in the editor, no collision */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	UBoxComponent* Area;

	/** Marks the volume as not walkable so the navigation mesh never leads a monster inside */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	UNavModifierComponent* NavBlock;

	/** Editor-only label marking the volume */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	UTextRenderComponent* Label;

#if WITH_EDITORONLY_DATA
	/** Editor icon so the volume can be clicked even when the box is large */
	UPROPERTY()
	UBillboardComponent* Sprite;
#endif

	/** Every zone in play, in any world. Zones add themselves on BeginPlay and drop out on EndPlay */
	static TArray<TWeakObjectPtr<AMonsterSafeZone>> Zones;

public:

	/** Constructor */
	AMonsterSafeZone();

	/**
	 *  Digs the map's terrain away under the box (draws it no more), for a zone covering a building set on the ground, such as the shelter.
	 *  The terrain otherwise runs through its floor and flickers. Only what is drawn changes; the terrain still collides
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Safe Zone")
	bool bCutGround = true;

	/** True while the point is inside this zone */
	bool Contains(const FVector& Point) const;

	/** True while the point is inside any zone of the world the context object lives in */
	static bool IsPointSafe(const UObject* WorldContext, const FVector& Point);

	/** True while the actor stands inside any zone of its own world. Null is never safe */
	static bool IsActorSafe(const AActor* Actor);

protected:

	/** Adds this zone to the registry */
	virtual void BeginPlay() override;

	/** Takes this zone out of the registry */
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Keeps the label above the box */
	virtual void OnConstruction(const FTransform& Transform) override;
};
