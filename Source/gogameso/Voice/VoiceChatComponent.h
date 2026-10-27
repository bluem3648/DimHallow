#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "VoiceChatComponent.generated.h"

class UVOIPTalker;
class USoundAttenuation;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FTalkingChangedDelegate, bool, bTalking);

/**
 *  Proximity voice chat for a player character.
 *  Every machine plays the other players' voices from their characters, fading out with distance.
 *  The owning player's machine tells the server when they start and stop talking, and the server lets monsters hear it
 */
UCLASS(ClassGroup=(Voice), meta=(BlueprintSpawnableComponent))
class GOGAMESO_API UVoiceChatComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	/** How far other players can hear this player's voice. It fades out to silence at this distance */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Voice Chat", meta = (ClampMin = 0, Units = "cm"))
	float VoiceRadius = 1500.0f;

	/** Optional attenuation for the voice. When set, it replaces the falloff worked out from the voice radius */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Voice Chat")
	USoundAttenuation* VoiceAttenuation;

	/** How far monsters can hear this player talking */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Voice Chat|Monster", meta = (ClampMin = 0, Units = "cm"))
	float NoiseRadius = 1500.0f;

	/** Time interval between noises reported to monsters while the player keeps talking */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Voice Chat|Monster", meta = (ClampMin = 0.05, Units = "s"))
	float NoiseInterval = 0.5f;

	/** Delegate called on every machine when this player starts or stops talking */
	UPROPERTY(BlueprintAssignable, Category="Voice Chat")
	FTalkingChangedDelegate OnTalkingChanged;

protected:

	/** How often to check the talking state and the talker registration */
	static constexpr float UpdateInterval = 0.1f;

	/** If true, this player is talking right now */
	UPROPERTY(ReplicatedUsing="OnRep_Talking")
	bool bTalking = false;

	/** Plays this player's voice from the character. Only exists on machines where someone else controls the character */
	UPROPERTY(Transient)
	UVOIPTalker* Talker;

	/** Falloff worked out from the voice radius. Created the first time it's needed */
	UPROPERTY(Transient)
	USoundAttenuation* RadiusAttenuation;

	/** Timer for checking the talking state and the talker registration */
	FTimerHandle UpdateTimer;

	/** Timer for the next noise reported to monsters while talking */
	FTimerHandle NoiseTimer;

public:

	/** Constructor */
	UVoiceChatComponent();

	/** Replicated properties */
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Returns true if this player is talking right now */
	UFUNCTION(BlueprintPure, Category="Voice Chat")
	bool IsTalking() const { return bTalking; }

	/**
	 *  Returns the talker that plays this player's voice on this machine, or null if there is none.
	 *  Change its settings to play the voice differently, such as over a radio.
	 *  The engine applies them the next time the player starts talking
	 */
	UFUNCTION(BlueprintPure, Category="Voice Chat")
	UVOIPTalker* GetTalker() const { return Talker; }

protected:

	/** Gameplay initialization */
	virtual void BeginPlay() override;

	/** Gameplay cleanup */
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Checks the talking state on the owning machine, and keeps the talker registered on the others */
	void Update();

	/** Creates the talker for the owner's player, or registers it again if the engine dropped it */
	void UpdateTalker();

	/** Returns true if the local player controlling the owner is talking into their microphone */
	bool IsLocalPlayerTalking() const;

	/** Changes the talking state, and starts or stops reporting noise to monsters on the server */
	void SetTalking(bool bNewTalking);

	/** Tells the server the owning player started or stopped talking */
	UFUNCTION(Server, Reliable)
	void ServerSetTalking(bool bNewTalking);

	/** Lets monsters hear the player talking */
	void ReportNoise();

	/** Returns true if the owner is alive */
	bool CanMakeNoise() const;

	/** Returns the attenuation to play the voice with */
	USoundAttenuation* GetAttenuation();

	/** Called on clients when the talking state is replicated */
	UFUNCTION()
	void OnRep_Talking();
};
