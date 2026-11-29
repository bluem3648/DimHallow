#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/EngineTypes.h"
#include "LightSourceComponent.generated.h"

class ULocalLightComponent;

/**
 *  Marks its owner as a light source that monsters can perceive.
 *  Reads range and cone from a point/spot/rect light on the same actor.
 *  Lights without this component (sun, sky light, decorative lights) are ignored by monsters.
 */
UCLASS(ClassGroup=(Monster), meta=(BlueprintSpawnableComponent))
class DIMHALLOW_API ULightSourceComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	/** If false, monsters ignore this light source */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Light Source")
	bool bEnabled = true;

	/** Name of the light component to read from. If none, uses the first point/spot/rect light on the owner */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Light Source")
	FName TargetLightName;

	/** If true, uses ManualRadius instead of the light's attenuation radius */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Light Source")
	bool bOverrideRange = false;

	/** Light range to use when overriding, or when the owner has no light component */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Light Source", meta = (ClampMin = 0, Units = "cm"))
	float ManualRadius = 1000.0f;

	/** If true, uses ManualConeHalfAngle instead of the light's own cone */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Light Source")
	bool bManualCone = false;

	/** Cone half angle to use when bManualCone is set */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Light Source", meta = (ClampMin = 0, ClampMax = 180, Units = "deg"))
	float ManualConeHalfAngle = 45.0f;

	/** Trace channel used to test for obstacles between the light and a lit point */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Light Source")
	TEnumAsByte<ECollisionChannel> OcclusionChannel = ECC_Visibility;

	/**
	 *  If true, a monster that attacks at this light's origin ignores it for a while and moves on.
	 *  Turn off for lights monsters should keep hunting for as long as they're on, like a player's flashlight
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Light Source")
	bool bIgnoreAfterAttack = true;

	/**
	 *  If true, a light-drawn monster that perceives this light drops everything else and keeps attacking it until it goes out,
	 *  and players standing in it stay hidden. Used for decoys like a burning flare
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Light Source")
	bool bDecoy = false;

	/** If true, draws the range monsters perceive this light in. Monster.ShowLightSources 1 draws it for every light source */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Light Source")
	bool bShowDebug = false;

	/**
	 *  How far around the light monsters also look for its glow: the spots it actually shines on within this distance count as seeing
	 *  the light, so a bulb hidden by a lamp shade or inside a shed still shows where its light spills out. 0 only the light itself
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Light Source", meta = (ClampMin = 0, Units = "cm"))
	float GlowSampleDistance = 350.0f;

protected:

	/** Light component this source reads its range and cone from */
	TWeakObjectPtr<ULocalLightComponent> TargetLight;

	/** Spots the light shines on, worked out from where the light was at GlowPointsOrigin; refreshed when the light moves or turns */
	mutable TArray<FVector> GlowPoints;
	mutable FVector GlowPointsOrigin = FVector(TNumericLimits<float>::Max());
	mutable FVector GlowPointsDirection = FVector::ZeroVector;

public:

	/** Constructor */
	ULightSourceComponent();

	/** Draws debug info */
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

protected:

	/** Gameplay initialization */
	virtual void BeginPlay() override;

	/** Gameplay cleanup */
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

public:

	/** Returns true if this source is enabled and its light is currently emitting */
	UFUNCTION(BlueprintPure, Category="Light Source")
	bool IsLightOn() const;

	/** Returns the world location the light is emitted from */
	UFUNCTION(BlueprintPure, Category="Light Source")
	FVector GetSourceLocation() const;

	/** Returns the direction the light is pointing */
	UFUNCTION(BlueprintPure, Category="Light Source")
	FVector GetSourceDirection() const;

	/** Returns the light's range */
	UFUNCTION(BlueprintPure, Category="Light Source")
	float GetLightRadius() const;

	/** Returns true if the light is restricted to a cone, and outputs its half angle in degrees */
	UFUNCTION(BlueprintPure, Category="Light Source")
	bool GetConeHalfAngle(float& OutHalfAngle) const;

	/** Returns true if the point is within the light's range and cone with no obstacle in between */
	UFUNCTION(BlueprintCallable, Category="Light Source")
	bool IsPointLit(const FVector& Point, const AActor* IgnoreActor = nullptr) const;

	/** Returns true if any part of the actor's body is lit by this source */
	UFUNCTION(BlueprintCallable, Category="Light Source")
	bool IsActorLit(const AActor* Actor) const;

	/** Spots around the light that it shines on, within GlowSampleDistance, a little off the surfaces they lie on. Empty when the distance is 0 */
	const TArray<FVector>& GetGlowPoints() const;
};
