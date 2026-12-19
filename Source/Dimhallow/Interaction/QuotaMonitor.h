#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "QuotaMonitor.generated.h"

/**
 *  Floor-standing Cold War bunker command mainframe and status board against the shelter wall beside the sell lift,
 *  that shows the round's quota: how much has been sold towards it, where the escape keycard is, what went to the room money
 *  past the quota and how long until more monsters come. Only something to look at: every machine puts up its own
 *  (ASellMachineActor) and reads the replicated round state. The actor stands on the floor against the wall, facing out.
 *  The model is SM_QuotaBoard (SourceArt/Interaction/QuotaBoard)
 */
UCLASS(NotPlaceable)
class DIMHALLOW_API AQuotaMonitor : public AActor
{
	GENERATED_BODY()
public:
	/** Builds the board and its screen */
	AQuotaMonitor();
	virtual void OnConstruction(const FTransform& Transform) override;
protected:
	UPROPERTY(VisibleAnywhere, Category="Quota|Monitor") TObjectPtr<USceneComponent> Root;
	/** The board itself */
	UPROPERTY(VisibleAnywhere, Category="Quota|Monitor") TObjectPtr<class UStaticMeshComponent> Body;
	/** The quota screen, drawn over the glass */
	UPROPERTY(VisibleAnywhere, Category="Quota|Monitor") TObjectPtr<class UWidgetComponent> Screen;
	/** Warm light the strip under the valance throws down over the glass and the bench */
	UPROPERTY(VisibleAnywhere, Category="Quota|Monitor") TObjectPtr<class URectLightComponent> Glow;
	/** Size of the machine model. 1 is the model as built (260 x 130 cm glass in a 354 x 270 cm floor-standing console) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Quota|Monitor", meta = (ClampMin = 0.1)) float MonitorScale = 1.0f;
	/** Turn of the model so its glass faces the actor's +X. The model as built already looks toward +X */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Quota|Monitor", meta = (Units = "deg")) float MonitorYaw = 0.0f;
	/** Height of the model's base above the actor, which stands on the floor at the wall (0 for the floor-standing console) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Quota|Monitor", meta = (ClampMin = 0, Units = "cm")) float MountHeight = 0.0f;
	/** Middle of the glass face from the model's pivot (floor centre on the wall), before MonitorScale. X is toward the viewer */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Quota|Monitor", meta = (Units = "cm")) FVector ScreenOffset = FVector(36.6f, 0.0f, 171.0f);
	/** How far the glass leans back. The screen sits vertical in the console shroud */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Quota|Monitor", meta = (ClampMin = -45, ClampMax = 45, Units = "deg")) float ScreenPitch = 0.0f;
	/** Size of the glass, before MonitorScale */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Quota|Monitor", meta = (Units = "cm")) FVector2D ScreenSize = FVector2D(260.0f, 130.0f);
	/** How bright the screen glows */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Quota|Monitor", meta = (ClampMin = 0)) float ScreenBrightness = 1.6f;
	/** Where the canopy strip light sits from the model's pivot, before MonitorScale: tucked under the hood, aiming straight down */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Quota|Monitor", meta = (Units = "cm")) FVector GlowOffset = FVector(38.0f, 0.0f, 244.0f);
	/** Light the canopy strip throws down, and how far */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Quota|Monitor", meta = (ClampMin = 0, Units = "cd")) float GlowIntensity = 1.8f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Quota|Monitor", meta = (ClampMin = 0, Units = "cm")) float GlowRadius = 340.0f;
};
