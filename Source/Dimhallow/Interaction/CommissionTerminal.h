#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interaction/Interactable.h"
#include "CommissionTerminal.generated.h"

class ADimhallowCharacter;
class UCameraComponent;
class UCommissionScreenWidget;
class UPointLightComponent;
class UStaticMeshComponent;
class UWidgetComponent;

/**
 *  Old CRT on a pile of crates in the shelter where the team takes commissions (sub-missions). Its screen lists the round's offers
 *  from ARoundState and the one in progress. Pressing the interaction key on it moves the view into the screen and opens it full size
 *  with a mouse cursor: anyone may take a commission (one at a time) or give up the one in progress. The picks go to the server through
 *  ADimhallowPlayerController. Nothing about the terminal itself is replicated
 */
UCLASS()
class DIMHALLOW_API ACommissionTerminal : public AActor, public IInteractable
{
	GENERATED_BODY()

public:

	/** Constructor */
	ACommissionTerminal();

	/** Returns the prompt */
	virtual FText GetInteractionText_Implementation() const override;

	/** Local: moves the player's view into the screen and opens it full size. Does nothing for other players' characters */
	void BeginLocalUse(ADimhallowCharacter* User);

	/** Local: closes the full size screen and gives the view and controls back */
	void EndLocalUse();

	/** Returns true while the local player is looking into the screen */
	bool IsInUse() const { return UsingCharacter.IsValid(); }

	/** Returns true once commissions can no longer be taken: no round in play */
	bool IsLocked() const;

	/** Closes the screen when its user can no longer use it */
	virtual void Tick(float DeltaSeconds) override;

	/** Distance from the terminal within which the server accepts a pick */
	UPROPERTY(EditAnywhere, Category="Commission|Terminal", meta = (ClampMin = 50, Units = "cm"))
	float UseRange = 400.0f;

protected:

	/** Hands the world copy of the screen its terminal */
	virtual void BeginPlay() override;

	/** Closes the full size screen if the level ends while it is open */
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Places the screen and the view on the model */
	virtual void OnConstruction(const FTransform& Transform) override;

	/** Floor of the actor, at the foot of the stand. The screen faces +X */
	UPROPERTY(VisibleAnywhere, Category="Commission|Terminal")
	TObjectPtr<USceneComponent> Root;

	/** Lower crate of the stand */
	UPROPERTY(VisibleAnywhere, Category="Commission|Terminal")
	TObjectPtr<UStaticMeshComponent> StandLower;

	/** Upper crate of the stand, turned a little so the pile looks thrown together */
	UPROPERTY(VisibleAnywhere, Category="Commission|Terminal")
	TObjectPtr<UStaticMeshComponent> StandUpper;

	/** The monitor itself */
	UPROPERTY(VisibleAnywhere, Category="Commission|Terminal")
	TObjectPtr<UStaticMeshComponent> Body;

	/** Picture on the glass */
	UPROPERTY(VisibleAnywhere, Category="Commission|Terminal")
	TObjectPtr<UWidgetComponent> Screen;

	/** Where the view goes while the screen is used */
	UPROPERTY(VisibleAnywhere, Category="Commission|Terminal")
	TObjectPtr<UCameraComponent> ViewCamera;

	/** Faint green glow the screen throws around it */
	UPROPERTY(VisibleAnywhere, Category="Commission|Terminal")
	TObjectPtr<UPointLightComponent> Glow;

	/** Size of the monitor model. 1 is the model as imported, about 81 cm wide */
	UPROPERTY(EditAnywhere, Category="Commission|Terminal", meta = (ClampMin = 0.1, ClampMax = 3))
	float MonitorScale = 0.7f;

	/** Turn of the model so its glass faces +X. The model as imported looks toward +Y */
	UPROPERTY(EditAnywhere, Category="Commission|Terminal", meta = (Units = "deg"))
	float MonitorYaw = -90.0f;

	/** Height of the stand the monitor sits on */
	UPROPERTY(EditAnywhere, Category="Commission|Terminal", meta = (ClampMin = 0, Units = "cm"))
	float StandHeight = 92.0f;

	/** Middle of the glass from the middle of the model, at a MonitorScale of 1. X is toward the viewer */
	UPROPERTY(EditAnywhere, Category="Commission|Terminal", meta = (Units = "cm"))
	FVector ScreenOffset = FVector(37.0f, 0.0f, 8.0f);

	/** Width and height of the glass at a MonitorScale of 1 */
	UPROPERTY(EditAnywhere, Category="Commission|Terminal", meta = (Units = "cm"))
	FVector2D ScreenSize = FVector2D(60.0f, 45.0f);

	/** How far in front of the glass the view stands while the screen is used */
	UPROPERTY(EditAnywhere, Category="Commission|Terminal", meta = (ClampMin = 5, Units = "cm"))
	float ViewDistance = 45.0f;

	/** Seconds the view takes to move into and out of the screen */
	UPROPERTY(EditAnywhere, Category="Commission|Terminal", meta = (ClampMin = 0, Units = "s"))
	float ViewBlendTime = 0.35f;

	/** How much brighter than its widget colours the screen shines, so it reads in the dark shelter */
	UPROPERTY(EditAnywhere, Category="Commission|Terminal", meta = (ClampMin = 0.1, ClampMax = 10))
	float ScreenBrightness = 2.5f;

	/** How bright the screen's glow is */
	UPROPERTY(EditAnywhere, Category="Commission|Terminal", meta = (ClampMin = 0, Units = "cd"))
	float GlowIntensity = 6.0f;

	/** How far the screen's glow reaches */
	UPROPERTY(EditAnywhere, Category="Commission|Terminal", meta = (ClampMin = 0, Units = "cm"))
	float GlowRadius = 260.0f;

private:

	/** Local character looking into the screen */
	TWeakObjectPtr<ADimhallowCharacter> UsingCharacter;

	/** Full size copy of the screen while it is used */
	UPROPERTY(Transient)
	TObjectPtr<UCommissionScreenWidget> FullScreen;
};
