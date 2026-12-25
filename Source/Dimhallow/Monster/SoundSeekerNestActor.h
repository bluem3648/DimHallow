#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SoundSeekerNestActor.generated.h"

class APhonographItem;
class ASoundSeekerMonster;

/**
 *  Nest of the sound seekers, placed in the den cave (Lv_Cave_M03). Every machine hangs some spiders up
 *  only for show, at DecorationSpots. Once the map is ready the server fills the rest: living ones on the walls at WallSpots, and in the middle a phonograph (APhonographItem) that plays on and keeps them all calm.
 *  Taking the phonograph stops the music. After WakeDelay the whole nest goes for the spot it stood on, so whoever took it has that long to
 *  slip away quietly. From then on they hunt by sound like any other sound seeker, and climb back to their places when it is quiet.
 *  The phonograph commission (URetrievePhonographMission) is only offered on maps with a nest.
 *  Apart from the ones for show only the server acts; on clients it marks the place for the field map. Without a map generator it fills when the round starts, but only in a level with
 *  navigation bounds (the commission test level): in a showcase of modules it stays empty
 */
UCLASS()
class DIMHALLOW_API ASoundSeekerNestActor : public AActor
{
	GENERATED_BODY()
	friend class FSoundNestTest;

	/** The middle of the nest, on the floor */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<USceneComponent> Root;

	/** Where the phonograph stands, facing the way its horn points (-Y) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<USceneComponent> PhonographPoint;

public:

	/** Constructor */
	ASoundSeekerNestActor();

	/** Server: puts the phonograph and the spiders in. bWithMonsters leaves the spiders out. Does nothing the second time */
	void FillNest(bool bWithMonsters);

	/** Server: the phonograph that belongs here, or null before the nest is filled or once it is gone, such as sold */
	APhonographItem* GetPhonograph() const { return Phonograph.Get(); }

	/** Server: whether the phonograph was put in at some point */
	bool IsFilled() const { return bFilled; }

protected:

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Kind of spider living here */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Nest")
	TSubclassOf<ASoundSeekerMonster> SeekerClass;

	/** Kind of phonograph standing in the middle */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Nest")
	TSubclassOf<APhonographItem> PhonographClass;

	/** Places on the walls to hang from, relative to the nest: X points straight out of the rock. The real surface is looked for within WallReach */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Nest", meta = (MakeEditWidget))
	TArray<FTransform> WallSpots;

	/** Places on the floor, relative to the nest */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Nest", meta = (MakeEditWidget))
	TArray<FVector> FloorSpots;

	/** Where spiders hang only for show, one at every place, on walls or the roof: X points straight out of the rock, Z the way the head points.
	 *  They breathe but never let go, hear, attack or block anything */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Nest", meta = (MakeEditWidget))
	TArray<FTransform> DecorationSpots;

	/** Living spiders on the walls, at spots picked at random from WallSpots. They come down once the phonograph is taken */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Nest", meta = (ClampMin = 0))
	int32 WallSeekers = 4;

	/** Living spiders wandering on the floor, at spots picked at random from FloorSpots */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Nest", meta = (ClampMin = 0))
	int32 FloorSeekers = 0;

	/** How far from a wall spot, along its X, the rock may be */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Nest", meta = (ClampMin = 10, Units = "cm"))
	float WallReach = 120.0f;

	/** How far from the middle the spiders wander while nothing is heard */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Nest", meta = (ClampMin = 0, Units = "cm"))
	float WanderRadius = 420.0f;

	/** Time from the phonograph being taken until the whole nest goes for the spot it stood on */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Nest", meta = (ClampMin = 0, Units = "s"))
	float WakeDelay = 3.0f;

	/** How far from the phonograph's spot sound seekers are roused when the music stops. 0 rouses nobody: they only start to hear again */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Nest", meta = (ClampMin = 0, Units = "cm"))
	float WakeRadius = 2000.0f;

private:

	/** Server: the map is ready, fill the nest */
	UFUNCTION()
	void HandleMapReady(int32 Seed);

	/** Server: fills the nest of a level without a map generator once the round runs. Only levels with navigation bounds get here */
	void FillInTestLevel();

	/** Server: the phonograph was taken */
	void HandleTaken(APhonographItem* Item);

	/** Server: sends the spiders to where the phonograph stood */
	void WakeNest();

	/** Every machine: hangs the spiders that are only for show */
	void HangDecorations();

	/** Looks for the real rock along X of a place in the world, within WallReach. False if there is none */
	bool FindRock(const FTransform& Place, FHitResult& OutHit) const;

	/** Server: hangs a living spider on the wall at a place in the world. Null if there is no rock there or no floor to climb from */
	ASoundSeekerMonster* SpawnOnWall(const FTransform& Place);

	/** Server: puts one spider on the floor below a point */
	ASoundSeekerMonster* SpawnOnFloor(const FVector& Point);

	/** Server: the phonograph standing here */
	TWeakObjectPtr<APhonographItem> Phonograph;

	/** The spiders for show, on this machine */
	UPROPERTY(Transient)
	TArray<TObjectPtr<class USkeletalMeshComponent>> Decorations;

	/** Server: the living spiders */
	TArray<TWeakObjectPtr<ASoundSeekerMonster>> Seekers;

	/** Server: runs from the music stopping until the nest wakes */
	FTimerHandle WakeTimer;

	/** Server: waits for the round to run in a level without a map generator */
	FTimerHandle TestLevelTimer;

	/** Server: true once the nest was filled */
	bool bFilled = false;
};
