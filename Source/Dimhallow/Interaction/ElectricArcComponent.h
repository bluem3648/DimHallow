#pragma once

#include "CoreMinimal.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "ElectricArcComponent.generated.h"

class UPointLightComponent;

/**
 *  Stray current crackling over something: thin jagged blue-white arcs that jump to a new shape many times a second,
 *  with a flickering light. Only for show, each machine draws its own
 */
UCLASS(ClassGroup=(Effects))
class DIMHALLOW_API UElectricArcComponent : public UInstancedStaticMeshComponent
{
	GENERATED_BODY()

public:

	UElectricArcComponent();

	/**
	 *  This machine: lets arcs crawl over a box for Duration seconds, or until the component is destroyed if it is 0 or less.
	 *  Attached to Parent if there is one, with Box in Parent's space, else Box is in world space.
	 *  Returns null where nothing is drawn (dedicated server)
	 */
	static UElectricArcComponent* Spawn(AActor* Owner, USceneComponent* Parent, const FBox& Box, float Thickness, float LightRadius, float Duration);

	/** Brightest the flickering light gets, for arcs that should light up what is around them */
	void SetLightBrightness(float Intensity) { LightIntensity = FMath::Max(Intensity, 0.0f); }

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void OnComponentDestroyed(bool bDestroyingHierarchy) override;

protected:

	/** Arcs drawn at once */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Electric Arc", meta = (ClampMin = 1))
	int32 ArcCount = 4;

	/** Straight pieces each arc is made of. More pieces make it more jagged */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Electric Arc", meta = (ClampMin = 2))
	int32 Segments = 7;

	/** How far the arcs stray from a straight line, as a share of their length */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Electric Arc", meta = (ClampMin = 0))
	float Jaggedness = 0.16f;

	/** Time the arcs keep one shape */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Electric Arc", meta = (ClampMin = 0.01, Units = "s"))
	float ShapeTime = 0.045f;

	/** Chance of a moment without arcs, which makes the crackle stutter */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Electric Arc", meta = (ClampMin = 0, ClampMax = 1))
	float GapChance = 0.3f;

	/** Brightest the flickering light gets */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Electric Arc", meta = (ClampMin = 0))
	float LightIntensity = 5.0f;

private:

	/** Draws a new set of arcs */
	void Reshape();

	/** Adds one jagged arc between two points */
	void AddArc(const FVector& From, const FVector& To, int32 Pieces, float ArcWidth, TArray<FTransform>& OutPieces) const;

	/** Random point on the surface of the box */
	FVector RandomPointOnBox() const;

	/** Box the arcs crawl over, relative to this component */
	FVector Extent = FVector(10.0f);

	/** Width of an arc in cm */
	float Width = 0.3f;

	/** Seconds left, or negative to go on until destroyed */
	float TimeLeft = -1.0f;

	/** Seconds until the next shape */
	float ShapeLeft = 0.0f;

	UPROPERTY(Transient)
	TObjectPtr<UPointLightComponent> Light;
};
