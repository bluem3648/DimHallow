#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "QuotaMonitor.generated.h"

/**
 *  Old CRT on the workbench beside the shelter's start lift, which is also its sell lift, that shows the round's quota: how much has been sold towards it,
 *  where the escape keycard is, what the round has paid into the room money and how long until more monsters come.
 *  Only something to look at: every machine puts up its own (AStartLiftActor) and reads the replicated round state
 */
UCLASS(NotPlaceable)
class DIMHALLOW_API AQuotaMonitor : public AActor
{
	GENERATED_BODY()
public:
	/** Builds the monitor and its screen */
	AQuotaMonitor();
	virtual void OnConstruction(const FTransform& Transform) override;
protected:
	UPROPERTY(VisibleAnywhere, Category="Quota|Monitor") TObjectPtr<USceneComponent> Root;
	/** The CRT itself */
	UPROPERTY(VisibleAnywhere, Category="Quota|Monitor") TObjectPtr<class UStaticMeshComponent> Body;
	/** The quota screen, drawn over the glass */
	UPROPERTY(VisibleAnywhere, Category="Quota|Monitor") TObjectPtr<class UWidgetComponent> Screen;
	/** Green glow the screen throws on the bench */
	UPROPERTY(VisibleAnywhere, Category="Quota|Monitor") TObjectPtr<class UPointLightComponent> Glow;
	/** Size of the monitor model */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Quota|Monitor", meta = (ClampMin = 0.1)) float MonitorScale = 0.95f;
	/** Turn of the model so its glass faces the actor's +X */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Quota|Monitor", meta = (Units = "deg")) float MonitorYaw = -90.0f;
	/** Height of the surface the monitor stands on, above the actor: the workbench top */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Quota|Monitor", meta = (ClampMin = 0, Units = "cm")) float StandHeight = 92.0f;
	/** Middle of the glass from the middle of the model, before MonitorScale */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Quota|Monitor", meta = (Units = "cm")) FVector ScreenOffset = FVector(37.0f, 0.0f, 8.0f);
	/** Size of the glass, before MonitorScale */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Quota|Monitor", meta = (Units = "cm")) FVector2D ScreenSize = FVector2D(60.0f, 45.0f);
	/** How bright the screen glows */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Quota|Monitor", meta = (ClampMin = 0)) float ScreenBrightness = 2.5f;
	/** Light the screen throws, and how far */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Quota|Monitor", meta = (ClampMin = 0, Units = "cd")) float GlowIntensity = 3.0f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Quota|Monitor", meta = (ClampMin = 0, Units = "cm")) float GlowRadius = 220.0f;
};
