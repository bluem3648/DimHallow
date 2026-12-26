#pragma once

#include "CoreMinimal.h"
#include "Items/ItemBase.h"
#include "MusicBoxItem.generated.h"

class USoundSourceComponent;
class UStaticMeshComponent;
class UAudioComponent;
class USoundBase;

/**
 *  Wind-up music box. Holding the mouse button winds the crank, up to a limit. Letting go plays the music
 *  for longer than it was wound, while the crank and the drum turn back. It keeps playing out once wound,
 *  in the inventory or dropped on the floor. Sound-reactive monsters within range calm down while it plays
 */
UCLASS()
class DIMHALLOW_API AMusicBoxItem : public AItemBase
{
	GENERATED_BODY()
	friend class FItemUseTest;

protected:

	/** Plays the music and lets monsters hear it */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<USoundSourceComponent> SoundSource;

	/** Crank on the side of the box. Its pivot is the axle, turning around its Y axis */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UStaticMeshComponent> CrankMesh;

	/** Pinned drum inside the box. Its pivot is the drum's axis, turning around its Y axis */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UStaticMeshComponent> DrumMesh;

public:

	/** Constructor */
	AMusicBoxItem();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Adds the winding or playing state to the slot label */
	virtual FText GetSlotLabel() const override;

	/** The crank is the first moving part */
	virtual const UStaticMeshComponent* GetMovingPart() const override { return CrankMesh; }

	/** The drum is the second moving part */
	virtual const UStaticMeshComponent* GetSecondMovingPart() const override { return DrumMesh; }

	/** Turn of the crank (0) or the drum (1) for the current spring */
	virtual FQuat GetMovingPartTurn(int32 PartIndex) const override;

	/** Whether the holder is winding it right now */
	bool IsWinding() const { return bWinding; }

	/** Whether the music is playing */
	bool IsPlaying() const;

	/** How much more it calms than a plain music box */
	float GetCalmScale() const { return ForUpgrade(UpgradeCalmScale); }

	/** Upgrades this kind of item can take at the station: levels 1 to 3 */
	virtual int32 GetMaxUpgradeLevel() const override { return 3; }


	/** Seconds of winding stored in the spring right now */
	float GetSpring() const;

protected:

	/** A music box keeps playing after it is put down and stops by itself, so it stays awake on the network until then */
	virtual bool IsBusyOnFloor() const override { return bWinding || bUnwinding || IsPlaying(); }

	/** Longest the crank can be wound */
	UPROPERTY(EditAnywhere, Category="Item|Music Box", meta = (ClampMin = 0.1, Units = "s"))
	float MaxWindTime = 10.0f;

	/** Seconds of music for each second of winding */
	UPROPERTY(EditAnywhere, Category="Item|Music Box", meta = (ClampMin = 0.1))
	float PlayTimePerWindSecond = 2.0f;

	/** Play time at upgrade levels 1, 2 and 3, as a multiple of PlayTimePerWindSecond */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item|Upgrade")
	TArray<float> UpgradePlayTimeScale = { 1.0f, 1.5f, 2.0f };

	/** Fear it takes away from to players nearby at upgrade levels 1, 2 and 3, as a multiple of UFearComponent::MusicRecoveryPerSecond */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Item|Upgrade")
	TArray<float> UpgradeCalmScale = { 1.0f, 1.5f, 2.0f };

	/** Seconds of music per second of winding, after the upgrade */
	float GetPlayTimePerWindSecond() const { return PlayTimePerWindSecond * ForUpgrade(UpgradePlayTimeScale); }

	/** How far the crank turns for each second of winding. It turns back the same way while the music plays */
	UPROPERTY(EditAnywhere, Category="Item|Music Box", meta = (ClampMin = 0, Units = "deg"))
	float CrankTurnPerWindSecond = 360.0f;

	/** Drum turn for each turn of the crank, as through the gears */
	UPROPERTY(EditAnywhere, Category="Item|Music Box", meta = (ClampMin = 0))
	float DrumTurnPerCrankTurn = 0.25f;

	/** Ratchet clicks while the crank is wound. Use a looping sound. Stops once the spring is full */
	UPROPERTY(EditAnywhere, Category="Item|Music Box")
	TObjectPtr<USoundBase> WindSound;

	/** Volume of the winding clicks */
	UPROPERTY(EditAnywhere, Category="Item|Music Box", meta = (ClampMin = 0))
	float WindSoundVolume = 1.0f;

	/** Starts winding */
	virtual void StartUse() override;

	/** Lets go of the crank: the music plays for the wound time */
	virtual void StopUse() override;

	/** Hides the floor crank and drum while held */
	virtual void ApplyHeldState() override;

protected:

	/** Server time shared by every machine */
	double GetServerTime() const;

	/** Spring at the given server time */
	float GetSpringAt(double Now) const;

	/** Plays the winding clicks on this machine while the crank is being wound */
	void UpdateWindAudio();

	/** Server: stops the music and forgets the spring */
	void StopPlaying();

	/** Whether the holder is winding the crank */
	UPROPERTY(Replicated)
	bool bWinding = false;

	/** Whether the spring is running down while the music plays */
	UPROPERTY(Replicated)
	bool bUnwinding = false;

	/** Server time winding started */
	UPROPERTY(Replicated)
	double WindStartTime = 0.0;

	/** Spring left when winding started, so winding again during the music adds to it */
	UPROPERTY(Replicated)
	float WindStartSpring = 0.0f;

	/** Server time the music started */
	UPROPERTY(Replicated)
	double PlayStartTime = 0.0;

	/** Spring when the music started */
	UPROPERTY(Replicated)
	float PlayStartSpring = 0.0f;

	/** Plays the winding clicks on this machine. Created the first time they're needed */
	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> WindAudio;

	/** Placement of the crank and the drum on the box */
	FTransform CrankBase;
	FTransform DrumBase;
};
