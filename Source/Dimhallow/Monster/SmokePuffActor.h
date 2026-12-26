#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SmokePuffActor.generated.h"

class UStaticMeshComponent;
class UMaterialInstanceDynamic;

/**
 *  One burst of smoke that covers something small, spreads out and is gone. Made of a handful of flat pictures that face the camera
 *  Only for show: every machine spawns its own and it removes itself
 */
UCLASS()
class DIMHALLOW_API ASmokePuffActor : public AActor
{
	GENERATED_BODY()

public:

	/** Sets up an empty, unreplicated actor */
	ASmokePuffActor();

	/** Moves, grows and fades the puffs, and removes the actor after the last one */
	virtual void Tick(float DeltaTime) override;

protected:

	/** Makes the puffs */
	virtual void BeginPlay() override;

	/** Material of a puff, with the parameters Frame, Angle and Opacity */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Smoke")
	TObjectPtr<class UMaterialInterface> SmokeMaterial;

	/** Flat square, one metre wide, a puff is drawn on */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Smoke")
	TObjectPtr<class UStaticMesh> SpriteMesh;

	/** Number of puffs in the burst */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Smoke", meta = (ClampMin = 1, ClampMax = 40))
	int32 PuffCount = 20;

	/** How far from the middle the puffs start */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Smoke", meta = (ClampMin = 0, Units = "cm"))
	float StartRadius = 18.0f;

	/** Size of a puff when it starts */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Smoke", meta = (ClampMin = 1, Units = "cm"))
	float StartSize = 45.0f;

	/** Size of a puff when it has faded */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Smoke", meta = (ClampMin = 1, Units = "cm"))
	float EndSize = 125.0f;

	/** How far a puff drifts outwards over its life. Most of it happens right at the start */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Smoke", meta = (ClampMin = 0, Units = "cm"))
	float Spread = 38.0f;

	/** How far a puff rises over its life */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Smoke", meta = (ClampMin = 0, Units = "cm"))
	float Rise = 45.0f;

	/** How long a puff lasts. Each one lasts a little shorter or longer */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Smoke", meta = (ClampMin = 0.1, Units = "s"))
	float PuffLife = 1.8f;

	/** The puffs start spread over this long */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Smoke", meta = (ClampMin = 0, Units = "s"))
	float StartSpread = 0.25f;

	/** How solid a puff is at its thickest */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Smoke", meta = (ClampMin = 0, ClampMax = 1))
	float Thickness = 1.0f;

	/** How far the smoke stands in front of what it covers, towards the camera */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Smoke", meta = (ClampMin = 0, Units = "cm"))
	float TowardsCamera = 22.0f;

private:

	/** One flat picture of smoke */
	struct FPuff
	{
		/** Picture facing the camera. Owned by the actor */
		TWeakObjectPtr<UStaticMeshComponent> Sprite;
		/** Its own copy of the material. Kept alive by the sprite */
		TWeakObjectPtr<UMaterialInstanceDynamic> Material;
		/** Where it starts and which way it drifts */
		FVector Start = FVector::ZeroVector;
		FVector Drift = FVector::ZeroVector;
		/** When it starts after the burst, and how long it lasts */
		float Delay = 0.0f;
		float Life = 1.0f;
		/** Picture it starts from and how fast it turns */
		float Frame = 0.0f;
		float Angle = 0.0f;
		float Turn = 0.0f;
	};

	/** All puffs of the burst */
	TArray<FPuff> Puffs;

	/** Seconds since the burst */
	float Age = 0.0f;
};
