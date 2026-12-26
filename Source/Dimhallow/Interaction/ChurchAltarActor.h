#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interactable.h"
#include "ChurchAltarActor.generated.h"

class ADimhallowCharacter;
class UBoxComponent;
class UPointLightComponent;
class USoundBase;
class UStaticMeshComponent;

/** What the altar is doing */
UENUM(BlueprintType)
enum class EAltarState : uint8
{
	/** Waiting for a keepsake */
	Idle,
	/** A keepsake lies on it and its owner is on the way back. Afterwards it waits for the next keepsake again */
	Reviving
};

/**
 *  Altar of the ruined church. A teammate puts a dead player's keepsake (ARelicItem) on it, and after a while that player
 *  stands in front of it again with empty hands. Nobody has to stay and nothing interrupts it.
 *  It works any number of times: once a player is back it waits for the next keepsake.
 *  Place it on the floor at the foot of the altar mesh, facing the pews
 */
UCLASS()
class DIMHALLOW_API AChurchAltarActor : public AActor, public IInteractable
{
	GENERATED_BODY()

	/** What the player looks at. Covers the altar mesh */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UBoxComponent> HitBox;

	/** Keepsake lying on the altar */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UStaticMeshComponent> RelicMesh;

	/** Glow that grows until the player is back */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UPointLightComponent> Glow;

public:

	AChurchAltarActor();

	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual FText GetInteractionText_Implementation() const override;

	/** Returns the prompt for a player looking at it. bOutActionable is true if pressing E does something */
	FText GetPromptFor(const ADimhallowCharacter* Character, bool& bOutActionable) const;

	/** Server: puts the keepsake in the player's hand on the altar. Returns true if the revival began */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category="Altar")
	bool PlaceRelicOnServer(ADimhallowCharacter* Character);

	/** Returns what the altar is doing */
	UFUNCTION(BlueprintPure, Category="Altar")
	EAltarState GetAltarState() const { return State; }

	/** Returns the player on the way back, or null */
	UFUNCTION(BlueprintPure, Category="Altar")
	ADimhallowCharacter* GetReturning() const { return State == EAltarState::Reviving ? Returning : nullptr; }

	/** Returns the seconds until the player is back */
	UFUNCTION(BlueprintPure, Category="Altar")
	float GetRemaining() const;

protected:

	/** Time from placing the keepsake to the player standing there again */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Altar", meta = (ClampMin = 0.1, Units = "s"))
	float ReviveTime = 30.0f;

	/** Where the player comes back, from this actor */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Altar", meta = (MakeEditWidget))
	FVector ReturnSpot = FVector(210.0f, 0.0f, 0.0f);

	/** Brightness of the glow at its end */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Altar|Look", meta = (ClampMin = 0))
	float GlowIntensity = 3000.0f;

	/** Keepsake touching the stone */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Altar|Sound")
	TObjectPtr<USoundBase> PlaceSound;

	/** Beat while the player is on the way, faster toward the end */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Altar|Sound")
	TObjectPtr<USoundBase> BeatSound;

	/** The player coming back */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Altar|Sound")
	TObjectPtr<USoundBase> ReturnSound;

	/** How long before the return its sound starts, so that the rushing wind ends in the gasp just as the player wakes */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Altar|Sound", meta = (ClampMin = 0, Units = "s"))
	float ReturnSoundLead = 1.75f;

	/** How far the altar is heard */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Altar|Sound", meta = (ClampMin = 0, Units = "cm"))
	float SoundRadius = 2500.0f;

private:

	UPROPERTY(ReplicatedUsing = OnRep_State)
	EAltarState State = EAltarState::Idle;

	/** Player on the way back */
	UPROPERTY(Replicated)
	TObjectPtr<ADimhallowCharacter> Returning;

	/** Their name */
	UPROPERTY(Replicated)
	FString ReturningName;

	/** Server time the player comes back */
	UPROPERTY(Replicated)
	double ReturnAt = 0.0;

	/** Every machine: the player came back. Flashes the glow, and plays the return sound where its early start was missed */
	UFUNCTION(NetMulticast, Unreliable) void MulticastReturned();

	UFUNCTION() void OnRep_State();

	/** Server: brings the player back */
	void FinishOnServer();

	/** Server clock, the same on every machine */
	double ServerNow() const;

	/** Each machine: plays a sound at the altar */
	void PlayAt(USoundBase* Sound, float Volume, float Pitch) const;

	/** Time until the next beat */
	float NextBeat = 0.0f;

	/** The return's sound has started on this machine */
	bool bReturnHeard = false;

	/** Brightness of the flash as the player comes back, fading to 0 */
	float Flash = 0.0f;
};
