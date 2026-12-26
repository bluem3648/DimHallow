// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "DimhallowCharacter.h"
#include "HorrorCharacter.generated.h"

class UFootstepNoiseComponent;
class UHealthComponent;
class UHitEffectComponent;
class UInputAction;
class UVoiceChatComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUpdateSprintMeterDelegate, float, Percentage);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FSprintStateChangedDelegate, bool, bSprinting);

/**
 *  Simple first person horror character
 *  Provides stamina-based sprinting
 */
UCLASS(abstract)
class DIMHALLOW_API AHorrorCharacter : public ADimhallowCharacter
{
	GENERATED_BODY()
	friend class FSprintAuthorityTest;

public:
	/** Read-only replicated stamina fraction for the local HUD. */
	float GetStaminaFraction() const { return FMath::Clamp(SprintMeter / FMath::Max(SprintTime, 0.01f), 0.f, 1.f); }

	/** True while stamina ran out and is filling back up; running is not possible until it is full */
	bool IsRecoveringStamina() const { return bRecovering; }

	virtual bool IsSprintingNow() const override { return bSprinting && !bRecovering; }

private:

	/** Lets monsters hear the player running */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	UFootstepNoiseComponent* FootstepNoise;

	/** Plays the player's voice to nearby players and lets monsters hear it */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	UVoiceChatComponent* VoiceChat;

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

	/** If true, we're sprinting */
	UPROPERTY(ReplicatedUsing=OnRep_Sprint)
	bool bSprinting = false;

	/** If true, we're recovering stamina */
	UPROPERTY(ReplicatedUsing=OnRep_Sprint)
	bool bRecovering = false;

	/** Heavy breathing heard as the stamina runs out */
	UPROPERTY(EditAnywhere, Category="Recovery")
	TObjectPtr<class USoundBase> ExhaustedSound;

	/** How far other players hear the breathing */
	UPROPERTY(EditAnywhere, Category="Recovery", meta = (ClampMin = 1, Units = "cm"))
	float ExhaustedSoundRadius = 700.0f;

	/** How loud the breathing is to the player who is out of breath */
	UPROPERTY(EditAnywhere, Category="Recovery", meta = (ClampMin = 0))
	float ExhaustedSoundVolume = 0.5f;

	/** How loud the breathing is to everybody else nearby */
	UPROPERTY(EditAnywhere, Category="Recovery", meta = (ClampMin = 0))
	float ExhaustedSoundOthersVolume = 0.2f;

	/** The recovering state the breathing last saw on this machine */
	bool bWasRecovering = false;

	/** Default walk speed when not sprinting or recovering */
	UPROPERTY(EditAnywhere, Category="Walk")
	float WalkSpeed = 250.0f;

	/** Time interval for sprinting stamina ticks */
	UPROPERTY(EditAnywhere, Category="Sprint", meta = (ClampMin = 0, ClampMax = 1, Units = "s"))
	float SprintFixedTickTime = 0.03333f;

	/** Sprint stamina amount. Maxes at SprintTime */
	UPROPERTY(ReplicatedUsing=OnRep_Sprint)
	float SprintMeter = 0.0f;

	/** How long we can sprint for, in seconds */
	UPROPERTY(EditAnywhere, Category="Sprint", meta = (ClampMin = 0, ClampMax = 10, Units = "s"))
	float SprintTime = 5.0f;

	/** Walk speed while sprinting */
	UPROPERTY(EditAnywhere, Category="Sprint", meta = (ClampMin = 0, Units = "cm/s"))
	float SprintSpeed = 600.0f;

	/** Walk speed while recovering stamina */
	UPROPERTY(EditAnywhere, Category="Recovery", meta = (ClampMin = 0, Units = "cm/s"))
	float RecoveringWalkSpeed = 150.0f;

	/** Time it takes for the sprint meter to recover */
	UPROPERTY(EditAnywhere, Category="Recovery", meta = (ClampMin = 0, ClampMax = 10, Units = "s"))
	float RecoveryTime = 0.0f;

	/** Sprint tick timer */
	FTimerHandle SprintTimer;

public:
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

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

	/** Set up input action bindings */
	virtual void SetupPlayerInputComponent(UInputComponent* InputComponent) override;

protected:

	/** Starts sprinting behavior */
	UFUNCTION(BlueprintCallable, Category = "Input")
	void DoStartSprint();

	/** Stops sprinting behavior */
	UFUNCTION(BlueprintCallable, Category="Input")
	void DoEndSprint();

	/** Called while sprinting at a fixed time interval */
	void SprintFixedTick();
	UFUNCTION(Server, Reliable) void ServerSetSprinting(bool bRequested);
	UFUNCTION() void OnRep_Sprint();
};
