#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "RagdollAssetTools.generated.h"

class UPhysicsAsset;

/**
 *  Editor helpers for the physics assets that make dead monsters go limp, callable from editor Python
 */
UCLASS()
class DIMHALLOW_API URagdollAssetTools : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:

	/**
	 *  Stops every body of the physics asset from colliding with the others, so bodies that overlap in the mesh can't prop each other up or push apart.
	 *  Returns how many pairs were turned off. Marks the asset dirty; save it afterwards
	 */
	UFUNCTION(BlueprintCallable, Category="Monster|Editor")
	static int32 DisableSelfCollision(UPhysicsAsset* PhysicsAsset);

	/** One line per body: bone name and the size of each shape, in the mesh's own units */
	UFUNCTION(BlueprintCallable, Category="Monster|Editor")
	static TArray<FString> DescribeBodies(UPhysicsAsset* PhysicsAsset);

	/**
	 *  Thins every capsule and sphere to at most MaxRadius and every box to at most twice that across, keeping their centres and lengths,
	 *  so a limp body lies on the ground instead of propped up on fat shapes. Marks the asset dirty; save it afterwards
	 */
	UFUNCTION(BlueprintCallable, Category="Monster|Editor")
	static int32 ClampBodyThickness(UPhysicsAsset* PhysicsAsset, float MaxRadius);
};
