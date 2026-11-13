#pragma once

#include "CoreMinimal.h"
#include "MonsterBase.h"
#include "KidnapperMonster.generated.h"

/**
 *  The Kidnapper
 *  Wanders until it sees a player, then chases and grabs the first player it saw until it loses sight of them.
 *  Goes by sight alone: no roar before the chase, and light or sound make no difference to it.
 *  Its walk, chase and grab clips play exactly as made, with none of the base class's code-driven posture on top
 */
UCLASS()
class GOGAMESO_API AKidnapperMonster : public AMonsterBase
{
	GENERATED_BODY()

public:

	/** Sets up the Kidnapper's body and clips */
	AKidnapperMonster();

protected:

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

	//~Begin AMonsterBase interface
	virtual void UpdateState() override;
	//~End AMonsterBase interface

	/** Updates the record of which players are in sight and since when */
	void UpdateSeenPlayers();
};
