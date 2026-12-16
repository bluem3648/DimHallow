#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "RagdollAssetTools.generated.h"

class UPhysicsAsset;
class USkeletalMesh;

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

	/** One line per bone of the mesh: name, parent, and where it sits on the mesh in centimetres with its scale */
	UFUNCTION(BlueprintCallable, Category="Monster|Editor")
	static TArray<FString> DescribeBones(USkeletalMesh* Mesh);

	/**
	 *  Rebuilds the mesh's physics asset by hand: one capsule per bone in Bones, running from that bone to the matching bone in EndBones
	 *  (None: a ball of that radius), RadiiCm thick, measured in real centimetres so meshes whose bones carry a big scale still get
	 *  sensible bodies. Each body hangs from the nearest listed ancestor by a joint that swings SwingLimit and twists TwistLimit degrees.
	 *  Returns how many bodies were made. Marks the asset dirty; save it afterwards. Editor only
	 */
	UFUNCTION(BlueprintCallable, Category="Monster|Editor")
	static int32 BuildRagdoll(USkeletalMesh* Mesh, const TArray<FName>& Bones, const TArray<FName>& EndBones, const TArray<float>& RadiiCm, float SwingLimit = 40.0f, float TwistLimit = 25.0f);
};
