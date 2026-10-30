#pragma once
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "SurvivalHUDWidget.generated.h"

/** Local presentation of replicated health, stamina and teammate status. */
UCLASS()
class GOGAMESO_API USurvivalHUDWidget : public UUserWidget
{
	GENERATED_BODY()
protected:
	/** Creates the minimal corner HUD. */
	virtual TSharedRef<SWidget> RebuildWidget() override;
	/** Reads state without changing gameplay or network authority. */
	virtual void NativeTick(const FGeometry& Geometry, float DeltaTime) override;
	/** Local health value. */
	UPROPERTY(Transient) TObjectPtr<class UTextBlock> HealthText;
	/** Teammate roster and life state. */
	UPROPERTY(Transient) TObjectPtr<class UTextBlock> TeamText;
	/** Thin health and stamina meters. */
	UPROPERTY(Transient) TObjectPtr<class UProgressBar> HealthBar;
	/** Stamina comes from the horror character's replicated meter. */
	UPROPERTY(Transient) TObjectPtr<class UProgressBar> StaminaBar;
};
