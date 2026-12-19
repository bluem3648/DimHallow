#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "QuotaMonitor.generated.h"

/**
 *  Beaten-up control console on the workbench beside the shelter's sell lift that shows the round's quota: how much has been
 *  sold towards it, where the escape keycard is, what went to the room money past the quota and how long until more monsters
 *  come. Only something to look at: every machine puts up its own (ASellMachineActor) and reads the replicated round state.
 *  The model is SM_QuotaTerminal (SourceArt/Interaction/QuotaTerminal), its own mesh apart from the lobby's map monitor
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
	/** The console itself */
	UPROPERTY(VisibleAnywhere, Category="Quota|Monitor") TObjectPtr<class UStaticMeshComponent> Body;
	/** The quota screen, drawn over the glass */
	UPROPERTY(VisibleAnywhere, Category="Quota|Monitor") TObjectPtr<class UWidgetComponent> Screen;
	/** Green glow the screen throws on the bench */
	UPROPERTY(VisibleAnywhere, Category="Quota|Monitor") TObjectPtr<class UPointLightComponent> Glow;
	/** Size of the monitor model. 1 is the model as built: 86 x 64.5 cm glass on a 136 cm wide console */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Quota|Monitor", meta = (ClampMin = 0.1)) float MonitorScale = 1.0f;
	/** Turn of the model so its glass faces the actor's +X. The model as built already looks toward +X */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Quota|Monitor", meta = (Units = "deg")) float MonitorYaw = 0.0f;
	/** Height of the surface the monitor stands on, above the actor: the workbench top */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Quota|Monitor", meta = (ClampMin = 0, Units = "cm")) float StandHeight = 92.0f;
	/** Middle of the glass face from the model's pivot (the floor of its base), before MonitorScale. X is toward the viewer */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Quota|Monitor", meta = (Units = "cm")) FVector ScreenOffset = FVector(8.2f, 0.0f, 72.6f);
	/** How far the glass leans back, so the screen looks up at a standing player */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Quota|Monitor", meta = (ClampMin = -45, ClampMax = 45, Units = "deg")) float ScreenPitch = 10.0f;
	/** Size of the glass, before MonitorScale */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Quota|Monitor", meta = (Units = "cm")) FVector2D ScreenSize = FVector2D(86.0f, 64.5f);
	/** How bright the screen glows */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Quota|Monitor", meta = (ClampMin = 0)) float ScreenBrightness = 2.5f;
	/** Light the screen throws, and how far */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Quota|Monitor", meta = (ClampMin = 0, Units = "cd")) float GlowIntensity = 3.0f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Quota|Monitor", meta = (ClampMin = 0, Units = "cm")) float GlowRadius = 220.0f;
};
