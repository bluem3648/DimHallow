#pragma once

#include "CoreMinimal.h"
#include "Items/ItemBase.h"
#include "MusicBoxItem.generated.h"

class USoundSourceComponent;

/**
 *  Music box item. Plays while the holder keeps the mouse button pressed.
 *  Sound-reactive monsters within range calm down while it plays
 */
UCLASS()
class GOGAMESO_API AMusicBoxItem : public AItemBase
{
	GENERATED_BODY()

	/** Plays the music and lets monsters hear it */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<USoundSourceComponent> SoundSource;

public:

	/** Constructor */
	AMusicBoxItem();

	/** Adds the playing state to the slot label */
	virtual FText GetSlotLabel() const override;

protected:

	/** Starts playing */
	virtual void StartUse() override;

	/** Stops playing */
	virtual void StopUse() override;
};
