#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interactable.h"
#include "DoorActor.generated.h"

class ADimhallowCharacter;
class AMonsterBase;
class UStaticMeshComponent;
class USoundBase;

/** What a door is doing */
UENUM(BlueprintType)
enum class EDoorState : uint8
{
	Closed,
	Open,
	/** Knocked in by a monster. Stays that way for the round */
	Broken
};

/**
 *  A door of a module building with one or two leaves. E opens or closes it all the way; monsters do not hear it.
 *  The leaves are placed closed in the level; opening turns them by an angle or slides them.
 *  A closed door does not cut the navmesh, so monsters walk up to it and AMonsterBase decides there what to do:
 *  one that was chasing and saw it shut pounds on it, and breaks it if it notices somebody inside
 */
UCLASS()
class DIMHALLOW_API ADoorActor : public AActor, public IInteractable
{
	GENERATED_BODY()

	/** First leaf. Its origin is the hinge, its width runs along its Y axis */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UStaticMeshComponent> Leaf;

	/** Second leaf of a double door, mirrored with a Y scale of -1. No mesh for a single door */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UStaticMeshComponent> SecondLeaf;

	/** Covers the whole doorway while shut, so nothing sees through the gap between two leaves or a broken plank */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<class UBoxComponent> SightBlock;

public:

	/** Sets up the leaves and the default sounds */
	ADoorActor();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual FText GetInteractionText_Implementation() const override;

	/** Server: opens or closes the door for a player who is looking at it from close by */
	bool HandleInteractionRequest(ADimhallowCharacter* Character);

	/** Server: opens or closes the door. Monsters chasing somebody that can see it shut remember it */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category="Door")
	void SetOpenOnServer(bool bOpen);

	/** Server: the door falls in, away from the given point, and can't be closed again */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category="Door")
	void BreakOnServer(const FVector& From);

	/** Server: one blow on the door, heard and seen by everybody */
	UFUNCTION(NetMulticast, Unreliable)
	void MulticastKnock();

	/** Returns true if the door is shut */
	bool IsClosed() const { return State == EDoorState::Closed; }

	/** What the door is doing */
	UFUNCTION(BlueprintPure, Category="Door")
	EDoorState GetDoorState() const { return State; }

	/** Returns true if a closed leaf is in the way between the two points */
	bool BlocksSegment(const FVector& Start, const FVector& End) const;
	/** Middle of the doorway */
	UFUNCTION(BlueprintPure, Category="Door")
	FVector GetDoorCentre() const;

	/** Horizontal direction through the doorway */
	UFUNCTION(BlueprintPure, Category="Door")
	FVector GetDoorNormal() const;

	/** Half the width and half the height of the doorway, in cm */
	FVector2D GetDoorwayHalfSize() const;

	/** Usual height from floor to ceiling inside the building (the middle of what is measured), or 0 if there is no roof on either side */
	UFUNCTION(BlueprintPure, Category="Door")
	float GetInsideClearance() const;

	/** Returns true if the segment passes through the doorway, whether the door is open or not */
	bool CrossesDoorway(const FVector& Start, const FVector& End) const;

protected:

	/** How far the first leaf turns around its hinge when open. The second leaf turns the other way */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Door", meta = (ClampMin = -170, ClampMax = 170, Units = "deg"))
	float OpenAngle = 85.0f;

	/** How far the first leaf slides along its width when open, for a sliding door. The second leaf slides the other way */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Door", meta = (Units = "cm"))
	float OpenSlide = 0.0f;

	/** Time to open or close all the way */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Door", meta = (ClampMin = 0.05, Units = "s"))
	float MoveTime = 0.55f;

	/** If true the door stands open when the round begins */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Door")
	bool bStartOpen = false;

	/** Time a broken leaf takes to hit the floor */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Door|Break", meta = (ClampMin = 0.05, Units = "s"))
	float FallTime = 0.45f;

	/** How far a blow shakes the leaves */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Door|Break", meta = (ClampMin = 0, Units = "deg"))
	float KnockShakeAngle = 2.5f;

	/** Time a blow takes to settle */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Door|Break", meta = (ClampMin = 0.05, Units = "s"))
	float KnockShakeTime = 0.35f;

	/** Played when the door opens */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Door|Sound")
	TObjectPtr<USoundBase> OpenSound;

	/** Played when the door closes */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Door|Sound")
	TObjectPtr<USoundBase> CloseSound;

	/** Played on every blow of a monster */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Door|Sound")
	TObjectPtr<USoundBase> KnockSound;

	/** Played when the door gives way */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Door|Sound")
	TObjectPtr<USoundBase> BreakSound;

	/** Played instead when a big door gives way */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Door|Sound")
	TObjectPtr<USoundBase> BigBreakSound;

	/** Doorways at least this wide break with the big door's sound */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Door|Sound", meta = (ClampMin = 0, Units = "cm"))
	float BigDoorWidth = 180.0f;

	/** How far players hear the door being opened and closed */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Door|Sound", meta = (ClampMin = 0, Units = "cm"))
	float MoveSoundRadius = 1200.0f;

	/** How far players hear a monster at the door */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Door|Sound", meta = (ClampMin = 0, Units = "cm"))
	float KnockSoundRadius = 3000.0f;

	/** What the door is doing */
	UPROPERTY(ReplicatedUsing=OnRep_State)
	EDoorState State = EDoorState::Closed;

	/** Side the door fell to: 1 along GetDoorNormal, -1 against it */
	UPROPERTY(Replicated)
	float FallSide = 1.0f;

	/** Plays the sound of the change and starts the leaves moving */
	UFUNCTION()
	void OnRep_State();

private:

	/** GetInsideClearance's answer, worked out the first time it is asked. Negative until then */
	mutable float InsideClearance = -1.0f;

	/** Puts the leaves where OpenAlpha and FallAlpha say */
	void ApplyPose();

	/** Places one leaf. Side is 1 for the first and -1 for the second */
	void PoseLeaf(UStaticMeshComponent* Mesh, const FTransform& Closed, float Side) const;

	/** Covers the doorway once the leaves are shut */
	void UpdateSightBlock();

	/** Leaves let bodies through while they swing and until nobody stands in them */
	void UpdateBodyCollision();

	/** Plays a sound at the doorway that fades out at the radius */
	void PlayDoorSound(USoundBase* Sound, float Radius) const;

	/** Where the leaves are when shut, as placed in the level */
	FTransform LeafClosed;
	FTransform SecondClosed;

	/** Middle and facing of the doorway in actor space, measured while shut */
	FVector LocalCentre = FVector::ZeroVector;
	FVector LocalNormal = FVector::ForwardVector;

	/** 0 shut, 1 open */
	float OpenAlpha = 0.0f;

	/** 0 standing, 1 on the floor */
	float FallAlpha = 0.0f;

	/** Time of the last blow */
	float KnockTime = -100.0f;

	/** If true the leaves currently stop bodies */
	bool bBlocksBodies = true;

	/** Server: monsters that saw the door shut, and when */
	TMap<TWeakObjectPtr<const AMonsterBase>, float> Witnesses;
};
