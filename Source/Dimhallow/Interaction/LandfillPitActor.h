#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LandfillPitActor.generated.h"

/**
 *  The dumping hollow of the landfill module (Lv_Landfill_M01). Waste (AWasteItem) that comes to rest inside DumpZone, thrown in,
 *  dropped from the tipping deck or rolled in on the cart, is buried: it disappears with a thud and counts for the landfill commission.
 *  Placed in the module level. The field map marks it while a landfill commission is taken (ARoundState::bLandfillOnMap)
 */
UCLASS()
class DIMHALLOW_API ALandfillPitActor : public AActor
{
	GENERATED_BODY()

public:

	/** Constructor */
	ALandfillPitActor();

	/** Server: looks for waste lying in the hollow */
	virtual void Tick(float DeltaSeconds) override;

	/** Returns true if Location is inside the hollow */
	bool IsInPit(const FVector& Location) const;

	/** Server: buries Waste if it lies in the hollow and nobody holds it. Returns true if it was buried */
	bool TryBury(class AWasteItem* Waste);

protected:

	/** Root at the module's ground */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Landfill")
	TObjectPtr<USceneComponent> Root;

	/** Space of the hollow. Waste at rest inside it is buried. No collision: only its shape is used */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Landfill")
	TObjectPtr<class UBoxComponent> DumpZone;

	/** How often the server looks for waste in the hollow */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Landfill", meta = (ClampMin = 0.05, Units = "s"))
	float CheckInterval = 0.25f;

	/** Waste has to stay in the hollow this long before it is buried, so it is seen landing first */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Landfill", meta = (ClampMin = 0, Units = "s"))
	float SettleTime = 0.6f;

	/** Played where the waste is buried */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Landfill")
	TObjectPtr<class USoundBase> BurySound;

	/** How far players hear waste being buried */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Landfill", meta = (ClampMin = 1, Units = "cm"))
	float BurySoundRadius = 3000.0f;

	/** How far monsters hear waste being buried */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Landfill", meta = (ClampMin = 0, Units = "cm"))
	float BuryNoiseRadius = 1200.0f;

	/** Everyone: plays the bury sound at Location */
	UFUNCTION(NetMulticast, Unreliable)
	void MulticastPlayBury(FVector_NetQuantize Location);

private:

	/** Time since the last look */
	float CheckTimer = 0.0f;

	/** Waste seen resting in the hollow and since when (world seconds) */
	TMap<TWeakObjectPtr<class AWasteItem>, float> Settling;
};
