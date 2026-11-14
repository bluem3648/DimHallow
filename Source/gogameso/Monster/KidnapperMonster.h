#pragma once

#include "CoreMinimal.h"
#include "MonsterBase.h"
#include "KidnapperMonster.generated.h"

/**
 *  The Kidnapper
 *  Wanders until it sees a player, then chases and grabs the first player it saw until it loses sight of them.
 *  Goes by sight alone: no roar before the chase, and light or sound make no difference to it.
 *  It never hurts anyone. The grab stuffs the player into the sack on its back, it carries them off for a
 *  while, and then it puts them down wherever it has got to.
 *  Its walk, chase, grab and carry clips play exactly as made, with none of the base class's posture on top
 */
UCLASS()
class GOGAMESO_API AKidnapperMonster : public AMonsterBase
{
	GENERATED_BODY()

public:

	/** Sets up the Kidnapper's body, sack and clips */
	AKidnapperMonster();

	//~Begin AMonsterBase interface
	virtual bool SpectatesWhileHeld() const override { return true; }
	virtual FVector GetSpectatePivot() const override;
	/** The carried player is draped over the shoulder, so the base class's limp hang pose is what they wear */
	virtual bool HangsVictim() const override { return CarriedPlayer != nullptr; }
	virtual PlayerBodyPose::FHangSettings GetVictimHangSettings() const override;
	virtual float GetVictimHangAlpha() const override { return CarriedPlayer ? 1.0f : 0.0f; }
	virtual float GetExecuteTime() const override;
	virtual float GetHeldProgress() const override;
	//~End AMonsterBase interface

	/** Player riding in the sack right now, or null */
	class AgogamesoCharacter* GetCarriedPlayer() const { return CarriedPlayer; }

protected:

	/** Looping walk played while it is carrying a player */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation")
	TObjectPtr<UAnimSequence> CarryAnimation;

	/** Move speed at which the carry walk plays at its normal rate */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Animation", meta = (ClampMin = 1, Units = "cm/s"))
	float CarryAnimationSpeed = 91.0f;

	/** Where the carried player rides along the line from the left shoulder joint to the neck. 0 is right out on the shoulder, 1 is against the neck */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Carry", meta = (ClampMin = 0, ClampMax = 1))
	float SeatTowardNeck = 0.35f;

	/** How far the carried player sits above that point. Negative settles them down into the shoulder */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Carry", meta = (Units = "cm"))
	float SeatLift = 0.0f;

	/** Bones the seat is measured between, so the seat needs no guesswork about the mesh's axes */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Carry")
	FName SeatShoulderBone = TEXT("upperarm_l");

	/** Inner end of that line */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Carry")
	FName SeatNeckBone = TEXT("neck_01");

	/** Turn of the carried player against the monster, so their head hangs down its back and their legs down its front */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Carry", meta = (Units = "deg"))
	float CarriedYaw = 180.0f;

	/** How long it carries a player before setting them down */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Carry", meta = (ClampMin = 0, Units = "s"))
	float CarryDuration = 20.0f;

	/** Walk speed while carrying someone off */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Carry", meta = (ClampMin = 0, Units = "cm/s"))
	float CarrySpeed = 160.0f;

	/** How far from the grab it heads before wandering on with its load */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Carry", meta = (ClampMin = 0, Units = "cm"))
	float CarryAwayDistance = 2500.0f;

	/** How far in front of itself it sets the player down */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Carry", meta = (ClampMin = 0, Units = "cm"))
	float DropDistance = 90.0f;

	/** How long after setting someone down before it hunts again, so it doesn't snatch them straight back */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Carry", meta = (ClampMin = 0, Units = "s"))
	float DropCalmTime = 6.0f;

	/** Player in the sack. Replicated, so every machine shows the sack and hides that player */
	UPROPERTY(ReplicatedUsing = OnRep_CarriedPlayer)
	TObjectPtr<class AgogamesoCharacter> CarriedPlayer;

	/** Shows or hides the sack when the load changes */
	UFUNCTION()
	void OnRep_CarriedPlayer();

	/** Server: world time at which the current carry ends */
	float CarryEndTime = 0.0f;

	/** World time the current carry started on this machine, used as the clock for the limp swing */
	float CarryStartTime = 0.0f;

	/** Server: world time until which it leaves players alone after setting one down */
	float CalmUntilTime = 0.0f;

	/** Server: where it is heading with its load */
	FVector CarryGoal = FVector::ZeroVector;

	/** Server: picks a far away spot to carry the player to */
	void PickCarryGoal();

	/** Server: puts the player in the sack and starts the clock */
	void StartCarry(class AgogamesoCharacter* Player);

	/** Server: sets the player down in front of it and lets them go */
	void StopCarry();

	/** How long to keep chasing a player we can no longer see */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Monster|Sight", meta = (ClampMin = 0, Units = "s"))
	float LoseSightTime = 3.0f;

	/** When a player came into sight, and when we last saw them */
	struct FSeenPlayer
	{
		float FirstSeenTime = 0.0f;
		float LastSeenTime = 0.0f;
	};

	/** Player currently being chased. Kept until we lose them, even if other players are closer */
	TWeakObjectPtr<APawn> ChaseTarget;

	/** Players seen within the last LoseSightTime. The one that came into sight first wins when picking a target */
	TMap<TWeakObjectPtr<APawn>, FSeenPlayer> SeenPlayers;

protected:

	//~Begin AActor/AMonsterBase interface
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void Tick(float DeltaTime) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void UpdateState() override;
	virtual bool TakeAttackVictim(class AgogamesoCharacter* Player) override;
	virtual bool CanTouchAttack() const override { return CarriedPlayer == nullptr; }
	virtual UAnimSequence* GetPostureAnimation(float& OutPlayRate) const override;
	//~End AActor/AMonsterBase interface

	/** Updates the record of which players are in sight and since when */
	void UpdateSeenPlayers();
};
