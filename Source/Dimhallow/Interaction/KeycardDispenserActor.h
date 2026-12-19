// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interactable.h"
#include "KeycardDispenserActor.generated.h"

class ADimhallowCharacter;
class AKeycardItem;
class UPointLightComponent;
class USoundBase;
class UStaticMeshComponent;

/**
 *  Escape keycard dispenser in the shelter. Once the round's quota is filled (ARoundState::KeycardState is Ready) anyone can press
 *  its button to print the keycard, which drops onto the tray at its front. One keycard per round.
 *  The lamp on its roof glows red while the quota is open, flashes amber while a keycard waits, and goes out once it is printed
 */
UCLASS()
class DIMHALLOW_API AKeycardDispenserActor : public AActor, public IInteractable
{
	GENERATED_BODY()

	/** The machine. Blocks the interaction line, so looking at it is enough */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UStaticMeshComponent> Mesh;

	/** Light of the lamp on the roof */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UPointLightComponent> Lamp;

public:

	/** Constructor */
	AKeycardDispenserActor();

	virtual void Tick(float DeltaSeconds) override;
	virtual FText GetInteractionText_Implementation() const override;

	/** Returns the prompt for a player looking at it. bOutActionable is true if pressing E prints the keycard */
	FText GetPromptFor(const ADimhallowCharacter* Character, bool& bOutActionable) const;

	/** Server: the player pressed E on it. Checks that they look at it from close enough and prints the keycard */
	bool HandleInteractionRequest(ADimhallowCharacter* Character);

	/** Server: prints the keycard onto the tray if one is waiting. Returns it, or null */
	AKeycardItem* PrintKeycard();

protected:

	/** Where the printed card lands, from the actor: on the tray at the front */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Keycard|Dispenser", meta = (Units = "cm"))
	FVector TrayOffset = FVector(25.0f, 0.0f, 74.0f);

	/** Lamp brightness while the quota is still open */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Keycard|Look", meta = (ClampMin = 0, Units = "cd"))
	float WaitingIntensity = 3.0f;

	/** Lamp brightness at the top of each flash while a keycard waits */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Keycard|Look", meta = (ClampMin = 0, Units = "cd"))
	float ReadyIntensity = 40.0f;

	/** Flashes of the lamp per second while a keycard waits */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Keycard|Look", meta = (ClampMin = 0.1, Units = "Hz"))
	float FlashRate = 1.2f;

	/** Played at the machine as it prints the card */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Keycard|Sound")
	TObjectPtr<USoundBase> PrintSound;

	/** How far the print is heard */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Keycard|Sound", meta = (ClampMin = 1, Units = "cm"))
	float SoundRadius = 1500.0f;

private:

	/** Plays the print sound here on every machine */
	UFUNCTION(NetMulticast, Unreliable)
	void MulticastPlayPrint();
};
