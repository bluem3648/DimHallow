#pragma once

#include "CoreMinimal.h"
#include "Items/ItemBase.h"
#include "RelicItem.generated.h"

class ADimhallowCharacter;

/**
 *  Cremation urn a player leaves behind when they die for good. A teammate carries it to the church altar
 *  (AChurchAltarActor) to bring that player back. It is carried in one hand and shows whose it is
 */
UCLASS()
class DIMHALLOW_API ARelicItem : public AItemBase
{
	GENERATED_BODY()

public:

	/** Sets up the box's mesh and how it is held */
	ARelicItem();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Server: makes this the keepsake of the player */
	void SetDeceased(ADimhallowCharacter* Character);

	/** Returns the player it belongs to, or null if they left */
	UFUNCTION(BlueprintPure, Category="Item|Relic")
	ADimhallowCharacter* GetDeceased() const { return Deceased; }

	/** Returns the name of the player it belongs to */
	const FString& GetDeceasedName() const { return DeceasedName; }

	/** Returns true if its owner is dead and can be brought back */
	UFUNCTION(BlueprintPure, Category="Item|Relic")
	bool CanRevive() const;

private:

	/** Player it belongs to */
	UPROPERTY(Replicated)
	TObjectPtr<ADimhallowCharacter> Deceased;

	/** Their name, kept in case they leave */
	UPROPERTY(ReplicatedUsing = OnRep_DeceasedName)
	FString DeceasedName;

	UFUNCTION() void OnRep_DeceasedName();
};
