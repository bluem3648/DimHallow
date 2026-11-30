#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interactable.h"
#include "GeneratorBatteryBox.generated.h"

class AGeneratorActor;
class ADimhallowCharacter;
class UBoxComponent;

/**
 *  The control box on a generator, as its own thing to look at and press E on: the battery goes in here.
 *  Spawned and attached by the server's generator, replicated so every machine's interaction trace can find it.
 *  Without the battery in hand it only says there is no battery; with it, E puts it in (AGeneratorActor::InstallBattery)
 */
UCLASS(NotBlueprintable)
class DIMHALLOW_API AGeneratorBatteryBox : public AActor, public IInteractable
{
	GENERATED_BODY()

public:

	/** Sets up the hit box that interaction traces stop on */
	AGeneratorBatteryBox();

	/** Server: ties the box to its generator and sizes the hit box to the control box */
	void Setup(AGeneratorActor* InGenerator, const FVector& Extent);

	/** The generator this box belongs to */
	AGeneratorActor* GetGenerator() const { return Generator; }

	/** Prompt for this player looking at the box, and whether E does anything */
	FText GetPromptFor(const ADimhallowCharacter* Character, bool& bOutActionable) const;

	/** Turns the hit box off once the battery is in, so looking at the control box finds the generator again */
	void RefreshCollision();

	virtual void BeginPlay() override;
	virtual FText GetInteractionText_Implementation() const override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:

	/** Stops interaction traces just around the control box */
	UPROPERTY(VisibleAnywhere, Category="Generator")
	TObjectPtr<UBoxComponent> HitBox;

	/** The generator this box belongs to. Replicated so clients can show its state */
	UPROPERTY(ReplicatedUsing=OnRep_Generator)
	TObjectPtr<AGeneratorActor> Generator;

	UFUNCTION() void OnRep_Generator() { RefreshCollision(); }
};
