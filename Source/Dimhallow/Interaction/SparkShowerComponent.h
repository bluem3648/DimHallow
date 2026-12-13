#pragma once

#include "CoreMinimal.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "SparkShowerComponent.generated.h"

/** How one shower of sparks looks */
USTRUCT(BlueprintType)
struct FSparkShowerSettings
{
	GENERATED_BODY()

	/** Shortest and longest number of sparks in one shower */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Sparks", meta = (ClampMin = 1))
	FIntPoint Count = FIntPoint(25, 40);

	/** Slowest and fastest a spark flies off */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Sparks", meta = (ClampMin = 0, Units = "cm/s"))
	FVector2D Speed = FVector2D(250.0, 700.0);

	/** Shortest and longest time a spark glows before it goes out */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Sparks", meta = (ClampMin = 0.05, Units = "s"))
	FVector2D Lifetime = FVector2D(0.4, 1.1);

	/** How hard the sparks fall */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Sparks", meta = (ClampMin = 0, Units = "CentimetersPerSecondSquared"))
	float Gravity = 980.0f;

	/** Width of a spark streak */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Sparks", meta = (ClampMin = 0, Units = "cm"))
	float Width = 2.5f;

	/** How long a streak is drawn, as the distance the spark flies in this time */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Sparks", meta = (ClampMin = 0, Units = "s"))
	float StreakTime = 0.06f;

	/** Color of a fresh spark, white-hot */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Sparks")
	FLinearColor HotColor = FLinearColor(1.0f, 0.85f, 0.5f);

	/** Color a spark cools to before it goes out */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Sparks")
	FLinearColor CoolColor = FLinearColor(1.0f, 0.3f, 0.03f);

	/** How bright the sparks glow */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Sparks", meta = (ClampMin = 0))
	float Glow = 80.0f;
};

/**
 *  A shower of hot sparks like welding: bright streaks fly out of one point, fall and go out.
 *  Only for show, each machine draws its own, and it removes itself when the last spark is out
 */
UCLASS(ClassGroup=(Effects))
class DIMHALLOW_API USparkShowerComponent : public UInstancedStaticMeshComponent
{
	GENERATED_BODY()

public:

	USparkShowerComponent();

	/** This machine: throws one shower of sparks from Location. Returns null where nothing is drawn (dedicated server) */
	static USparkShowerComponent* Spawn(AActor* Owner, const FVector& Location, const FSparkShowerSettings& Settings);

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:

	struct FSpark
	{
		FVector Position;
		FVector Velocity;
		float Age;
		float Life;
	};

	/** Moves the sparks and draws them again */
	void Redraw();

	/** Sparks still glowing, relative to this component */
	TArray<FSpark> Sparks;

	FSparkShowerSettings Settings;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> Material;
};
