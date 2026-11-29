#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "VoidHandStrike.generated.h"

/**
 *  Giant black hand that drops out of the sky onto one player and presses them into the ground.
 *  AEdgeFieldDeathZone spawns it for a player who stayed in the edge field too long.
 *  The fall is driven by a replicated start time, so every machine plays the same motion
 *  without the actor's location being replicated every frame.
 */
UCLASS(Blueprintable)
class DIMHALLOW_API AVoidHandStrike : public AActor
{
	GENERATED_BODY()

public:

	/** Constructor */
	AVoidHandStrike();

	/** Drives the hand down, holds it, then pulls it back into the sky */
	virtual void Tick(float DeltaSeconds) override;

	/** Replicated properties */
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Server: starts the strike. The actor must already sit at the spot the palm should land on.
	 *  Victim is killed the moment the palm touches down, and may be null to play the strike alone */
	void StrikeOnServer(class ADimhallowCharacter* Victim, bool bKillOutright = true);

	/** Seconds the hand hangs in the sky before it drops. Zero by default: a hand that announces
	 *  itself where it will land can be walked away from, and the warning belongs to the zone
	 *  (AEdgeFieldDeathZone), which cries out well before the hand is on its way */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="VoidHand|Strike", meta=(ClampMin=0, Units="s"))
	float WarningTime = 0.0f;

	/** The slam as the palm hits the ground. Every machine plays it on its own, off the same
	 *  landing time, so nothing has to be sent for it */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="VoidHand|Strike")
	TObjectPtr<class USoundBase> ImpactSound;

	/** How loud the slam is */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="VoidHand|Strike", meta=(ClampMin=0, ClampMax=10))
	float ImpactVolume = 1.5f;

	/** Height the palm starts from, straight above where it lands */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="VoidHand|Strike", meta=(ClampMin=100, Units="cm"))
	float StartHeight = 6000.0f;

	/** Seconds the hand takes to come down */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="VoidHand|Strike", meta=(ClampMin=0.05, Units="s"))
	float DescendTime = 0.8f;

	/** Seconds the hand stays pressed down on the body */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="VoidHand|Strike", meta=(ClampMin=0, Units="s"))
	float HoldTime = 1.6f;

	/** Seconds the hand takes to rise back out of sight */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="VoidHand|Strike", meta=(ClampMin=0.05, Units="s"))
	float RetractTime = 1.4f;

	/** How far up the arm is stretched. The arm mesh is 10 m long, so 6 reaches 60 m above the wrist */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="VoidHand|Strike", meta=(ClampMin=1))
	float ArmLengthScale = 6.0f;

	/** Where the arm sits on the hand mesh. Matches the socket the hand's forearm stub ends at */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="VoidHand|Strike")
	FVector ArmSocketOffset = FVector(-40.0f, 0.0f, 1100.0f);

protected:

	/** Puts the hand at its starting height before the first tick */
	virtual void BeginPlay() override;

	/** Stays on the spot the palm lands on. The hand slides up and down along it, so moving the hand
	 *  never drags the actor off the victim */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="VoidHand")
	TObjectPtr<class USceneComponent> LandingPoint;

	/** The hand itself. Its origin is the point under the palm that touches the ground */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="VoidHand")
	TObjectPtr<class UStaticMeshComponent> HandMesh;

	/** The arm, stacked on the hand's wrist socket and stretched up into the sky */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="VoidHand")
	TObjectPtr<class UStaticMeshComponent> ArmMesh;

	/** Server world time the fall started at, or a negative value while the hand waits */
	UPROPERTY(ReplicatedUsing=OnRep_StrikeStartTime)
	double StrikeStartTime = -1.0;

	/** Player the palm kills on landing. Server only */
	TWeakObjectPtr<class ADimhallowCharacter> Target;

	/** Whether the landing kills outright or only downs the player. Server only */
	bool bKillTargetOutright = true;

	/** Whether the landing has already been handled. Server only */
	bool bLanded = false;

	/** Whether the slam has already been played on this machine */
	bool bImpactPlayed = false;


	/** Starts ticking on clients once the server hands over the start time */
	UFUNCTION()
	void OnRep_StrikeStartTime();

	/** Height of the palm above its landing point for a given time since the strike started */
	float GetPalmHeight(float SecondsSinceStart) const;

	/** Server world time, which every machine agrees on */
	double GetServerNow() const;
};
