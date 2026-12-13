#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interaction/SparkShowerComponent.h"
#include "PylonShock.generated.h"

class ADimhallowCharacter;
class AItemBase;
class USoundBase;

/**
 *  The fallen pylon still carries current. From time to time a metal item a player carries nearby crackles for a moment
 *  and then stops working for a while. Dropping it during the crackle saves it. Arcs crackle on the tower as a hint.
 *  The server picks the items, the arcs on the tower are drawn by each machine on its own
 */
UCLASS()
class DIMHALLOW_API APylonShock : public AActor
{
	GENERATED_BODY()

public:

	APylonShock();

	virtual void BeginPlay() override;

	/** Server: picks a metal item the player carries and warns of the shock. False if there is none to pick */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category="Pylon")
	bool ShockPlayer(ADimhallowCharacter* Character);

protected:

	/** Players within this distance of the actor, measured on the ground, get their items shocked */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pylon|Shock", meta = (ClampMin = 0, Units = "cm"))
	float ShockRadius = 1800.0f;

	/** Shortest and longest time near the tower until the next item is shocked, rolled for each player */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pylon|Shock", meta = (ClampMin = 0, Units = "s"))
	FVector2D ShockInterval = FVector2D(10.0, 22.0);

	/** How long the item crackles before it fails. Dropping it in this time saves it */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pylon|Shock", meta = (ClampMin = 0, Units = "s"))
	float WarningTime = 1.5f;

	/** Shortest and longest time the item doesn't work */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pylon|Shock", meta = (ClampMin = 0, Units = "s"))
	FVector2D ShortedTime = FVector2D(20.0, 30.0);

	/** Places on the tower where arcs crackle, relative to this actor */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pylon|Arcs", meta = (MakeEditWidget = true))
	TArray<FVector> SparkPoints;

	/** Shortest and longest time between two crackles on the tower */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pylon|Arcs", meta = (ClampMin = 0.1, Units = "s"))
	FVector2D SparkInterval = FVector2D(1.5, 6.0);

	/** Size of a crackle on the tower */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pylon|Arcs", meta = (ClampMin = 0, Units = "cm"))
	float ArcRadius = 130.0f;

	/** Width of the arcs on the tower */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pylon|Arcs", meta = (ClampMin = 0, Units = "cm"))
	float ArcWidth = 5.0f;

	/** Shortest and longest time one crackle on the tower lasts */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pylon|Arcs", meta = (ClampMin = 0.05, Units = "s"))
	FVector2D ArcDuration = FVector2D(0.3, 0.9);

	/** Sound of a short crackle on the tower. Monsters don't hear it */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pylon|Arcs")
	TObjectPtr<USoundBase> ShortSparkSound;

	/** Sound of a long crackle on the tower. Monsters don't hear it */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pylon|Arcs")
	TObjectPtr<USoundBase> LongSparkSound;

	/** Crackles lasting at least this long use the long sound */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pylon|Arcs", meta = (ClampMin = 0, Units = "s"))
	float LongSparkTime = 0.6f;

	/** How long the sound takes to die once the arc is gone */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pylon|Arcs", meta = (ClampMin = 0, Units = "s"))
	float SparkSoundFadeTime = 0.45f;

	/** How far the crackle on the tower carries */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pylon|Arcs", meta = (ClampMin = 0, Units = "cm"))
	float SparkSoundRadius = 3000.0f;

	/** Volume of the crackle on the tower */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pylon|Arcs", meta = (ClampMin = 0))
	float SparkSoundVolume = 0.5f;

	/** Brightest the blue flicker of an arc on the tower gets, enough to show the steel around it in the dark */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pylon|Arcs", meta = (ClampMin = 0))
	float ArcLightIntensity = 60.0f;

	/** How far the flicker of an arc on the tower reaches */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pylon|Arcs", meta = (ClampMin = 0, Units = "cm"))
	float ArcLightRadius = 1200.0f;

	/** Shower of hot sparks thrown off where an arc on the tower strikes, like welding */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pylon|Arcs")
	FSparkShowerSettings SparkShower;

	/** Spark showers during one crackle, at random spots on it */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pylon|Arcs", meta = (ClampMin = 0))
	FIntPoint SparkBursts = FIntPoint(1, 3);

private:

	/** Server: shocks the players whose time is up */
	void CheckPlayers();

	/** Each machine: draws one crackle on the tower and sets up the next */
	void SparkTower();

	/** Server: when each player near the tower is shocked next */
	TMap<TWeakObjectPtr<ADimhallowCharacter>, double> NextShock;

	FTimerHandle CheckTimer;
	FTimerHandle SparkTimer;
};
