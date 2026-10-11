// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "gogamesoCharacter.h"
#include "HorrorCharacter.generated.h"

class USpotLightComponent;
class ULightSourceComponent;
class UFootstepNoiseComponent;
class UHealthComponent;
class UHitEffectComponent;
class UInputAction;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUpdateSprintMeterDelegate, float, Percentage);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FSprintStateChangedDelegate, bool, bSprinting);

/**
 *  Simple first person horror character
 *  Provides stamina-based sprinting
 */
UCLASS(abstract)
class GOGAMESO_API AHorrorCharacter : public AgogamesoCharacter
{
	GENERATED_BODY()

	/** Player light source */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	USpotLightComponent* SpotLight;

	/** Lets monsters perceive the player light source */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	ULightSourceComponent* LightSource;

	/** Lets monsters hear the player running */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	UFootstepNoiseComponent* FootstepNoise;

	/** Player health */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	UHealthComponent* Health;

	/** Flashes the screen edges red when the player is hit */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	UHitEffectComponent* HitEffect;

protected:

	/** Fire weapon input action */
	UPROPERTY(EditAnywhere, Category ="Input")
	UInputAction* SprintAction;

	/** Flashlight toggle input action */
	UPROPERTY(EditAnywhere, Category ="Input")
	UInputAction* FlashlightAction;

	/** If true, the flashlight is on. Synced to all players */
	UPROPERTY(ReplicatedUsing="OnRep_FlashlightOn", BlueprintReadOnly, Category="Flashlight")
	bool bFlashlightOn = true;

	/** If true, we're sprinting */
	bool bSprinting = false;

	/** If true, we're recovering stamina */
	bool bRecovering = false;

	/** Default walk speed when not sprinting or recovering */
	UPROPERTY(EditAnywhere, Category="Walk")
	float WalkSpeed = 250.0f;

	/** Time interval for sprinting stamina ticks */
	UPROPERTY(EditAnywhere, Category="Sprint", meta = (ClampMin = 0, ClampMax = 1, Units = "s"))
	float SprintFixedTickTime = 0.03333f;

	/** Sprint stamina amount. Maxes at SprintTime */
	float SprintMeter = 0.0f;

	/** How long we can sprint for, in seconds */
	UPROPERTY(EditAnywhere, Category="Sprint", meta = (ClampMin = 0, ClampMax = 10, Units = "s"))
	float SprintTime = 3.0f;

	/** Walk speed while sprinting */
	UPROPERTY(EditAnywhere, Category="Sprint", meta = (ClampMin = 0, ClampMax = 10, Units = "cm/s"))
	float SprintSpeed = 600.0f;

	/** Walk speed while recovering stamina */
	UPROPERTY(EditAnywhere, Category="Recovery", meta = (ClampMin = 0, ClampMax = 10, Units = "cm/s"))
	float RecoveringWalkSpeed = 150.0f;

	/** Time it takes for the sprint meter to recover */
	UPROPERTY(EditAnywhere, Category="Recovery", meta = (ClampMin = 0, ClampMax = 10, Units = "s"))
	float RecoveryTime = 0.0f;

	/** Sprint tick timer */
	FTimerHandle SprintTimer;

public:

	/** Delegate called when the sprint meter should be updated */
	FUpdateSprintMeterDelegate OnSprintMeterUpdated;

	/** Delegate called when we start and stop sprinting */
	FSprintStateChangedDelegate OnSprintStateChanged;

protected:

	/** Constructor */
	AHorrorCharacter();

	/** Gameplay initialization */
	virtual void BeginPlay() override;

	/** Gameplay cleanup */
	virtual void EndPlay(EEndPlayReason::Type EndPlayReason) override;

	/** Keeps the flashlight aimed on machines that don't own this character */
	virtual void Tick(float DeltaTime) override;

	/** Set up input action bindings */
	virtual void SetupPlayerInputComponent(UInputComponent* InputComponent) override;

public:

	/** Replicated properties */
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:

	/** Starts sprinting behavior */
	UFUNCTION(BlueprintCallable, Category = "Input")
	void DoStartSprint();

	/** Stops sprinting behavior */
	UFUNCTION(BlueprintCallable, Category="Input")
	void DoEndSprint();

	/** Called while sprinting at a fixed time interval */
	void SprintFixedTick();

	/** Turns the flashlight on or off */
	UFUNCTION(BlueprintCallable, Category = "Input")
	void DoToggleFlashlight();

	/** Asks the server to turn the flashlight on or off */
	UFUNCTION(Server, Reliable)
	void ServerSetFlashlightOn(bool bOn);

	/** Test only: turns every calming sound source on or off with the G key, standing in for the music box item until it exists */
	void DoToggleCalmingSounds();

	/** Asks the server to turn every calming sound source on or off */
	UFUNCTION(Server, Reliable)
	void ServerToggleCalmingSounds();

	/** Test only: fires a single hitscan shot where we're looking with the T key, standing in for the shotgun until it exists */
	void DoTestShoot();

	/** Asks the server to fire the test shot */
	UFUNCTION(Server, Reliable)
	void ServerTestShoot();

	/** Called on clients when the flashlight state is replicated */
	UFUNCTION()
	void OnRep_FlashlightOn();

	/** Shows or hides the spotlight to match the flashlight state */
	void UpdateFlashlight();

public:

	/** Returns true if the flashlight is on */
	UFUNCTION(BlueprintPure, Category="Flashlight")
	bool IsFlashlightOn() const { return bFlashlightOn; }
};
