#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interactable.h"
#include "ExitKeySlot.generated.h"
class AExitGateActor;
class ADimhallowCharacter;
class UBoxComponent;
class UStaticMeshComponent;
/**
 *  Card slot on the exit's control box, as its own thing to look at and press E on: the escape keycard goes in here.
 *  Spawned on the control box by the server's exit gate and replicated so every machine's interaction trace finds it.
 *  A lamp beside the slot is red until the card is in, then green; the card stays sticking out of the slot
 */
UCLASS(NotBlueprintable)
class DIMHALLOW_API AExitKeySlot : public AActor, public IInteractable
{
	GENERATED_BODY()
public:
	/** Sets up the hit box, the slot plate, the lamp and the card shown once it is in */
	AExitKeySlot();
	/** Server: ties the slot to its exit */
	void Setup(AExitGateActor* InExit);
	/** The exit this slot opens */
	AExitGateActor* GetExit() const { return Exit; }
	/** Whether the keycard is in */
	bool IsCardIn() const { return bCardIn; }
	/** Server: shows the card in the slot and turns the lamp green */
	void SetCardIn();
	/** Prompt for this player looking at the slot, and whether E does anything */
	FText GetPromptFor(const ADimhallowCharacter* Character, bool& bOutActionable) const;
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual FText GetInteractionText_Implementation() const override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
protected:
	/** Stops interaction traces just around the slot */
	UPROPERTY(VisibleAnywhere, Category="Escape|Keycard") TObjectPtr<UBoxComponent> HitBox;
	/** Dark plate with the card slot, on the control box's face */
	UPROPERTY(VisibleAnywhere, Category="Escape|Keycard") TObjectPtr<UStaticMeshComponent> SlotPlate;
	/** Lamp beside the slot: red while it waits for the card, green once it is in */
	UPROPERTY(VisibleAnywhere, Category="Escape|Keycard") TObjectPtr<UStaticMeshComponent> Lamp;
	/** The card sticking out of the slot once it is in */
	UPROPERTY(VisibleAnywhere, Category="Escape|Keycard") TObjectPtr<UStaticMeshComponent> Card;
	/** Lamp colours while waiting and once the card is in, and how bright it glows */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Escape|Keycard") FLinearColor WaitingColor = FLinearColor(1.0f, 0.05f, 0.02f);
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Escape|Keycard") FLinearColor ReadyColor = FLinearColor(0.15f, 1.0f, 0.2f);
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Escape|Keycard", meta = (ClampMin = 0)) float LampGlow = 3.0f;
	/** How long the card takes to slide into the slot, and how far out of it it starts */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Escape|Keycard", meta = (ClampMin = 0, Units = "s")) float InsertTime = 1.0f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Escape|Keycard", meta = (ClampMin = 0, Units = "cm")) float InsertDistance = 10.0f;
	/** Click played once the card is all the way in, as the lamp turns green */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Escape|Keycard") TObjectPtr<class USoundBase> ClickSound;
	/** Time on this machine the card started sliding in, or negative while it is not moving */
	float InsertStartTime = -1.0f;
	/** Where the card rests once it is all the way in */
	FVector CardRestLocation = FVector::ZeroVector;
	/** The exit this slot opens. Replicated so clients can show its prompt */
	UPROPERTY(Replicated) TObjectPtr<AExitGateActor> Exit;
	/** Whether the card is in */
	UPROPERTY(ReplicatedUsing=OnRep_CardIn) bool bCardIn = false;
	UPROPERTY(Transient) TObjectPtr<class UMaterialInstanceDynamic> LampMaterial;
	UFUNCTION() void OnRep_CardIn();
};
