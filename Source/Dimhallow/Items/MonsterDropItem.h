#pragma once

#include "CoreMinimal.h"
#include "Items/ValuableItem.h"
#include "MonsterDropItem.generated.h"

class UPointLightComponent;

/**
 *  Trophy a monster leaves where it dies (AMonsterBase::DropItemClass). It sells at the shelter's start lift like any other valuable.
 *  One subclass per monster so each kind keeps its own class for saving and carrying over. Art is in SourceArt/Items/MonsterDrops
 */
UCLASS(Abstract)
class DIMHALLOW_API AMonsterDropItem : public AValuableItem
{
	GENERATED_BODY()

public:

	/** Sets the price and how the trophy is held */
	AMonsterDropItem();

	/** Server: called when a monster leaves the trophy behind. It glows until somebody first touches it */
	void StartGlow() { SetGlowing(true); }

	/** Returns true while the trophy glows */
	bool IsGlowing() const { return bGlowing; }

	/** Replicated properties */
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Server: picking it up ends the glow for good */
	virtual void OnPickedUp(APawn* NewHolder) override;

	/** Server: lifting it with right click ends the glow for good */
	virtual void SetGrabbedBy(APawn* Grabber) override;

protected:

	/** Constructor helper: loads /Game/Items/Meshes/MonsterDrops/<AssetName>/SM_Drop_<AssetName> and its icon, and sets the names */
	void SetUpDrop(const TCHAR* AssetName, const FText& Name);

	/** Constructor helper: makes the trophy Scale times its real size so it stands out on the ground, and sets its weight. Call after HandGripPoint is set */
	void SetDropSize(float Scale, float MassKg);

	/** Lets it rest on the open palm, for round things */
	void HoldOnPalm();

	/** Closes the fist around it, leaning the hand and the item forward together. Turn is the item's turn before leaning */
	void HoldInFist(const FRotator& Turn, float Lean = 0.0f);

	/** Soft glow that shows where the trophy fell. Only for the eye: monsters don't notice it */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Item|Glow")
	TObjectPtr<UPointLightComponent> GlowLight;

	/** Colour of the glow */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Item|Glow")
	FLinearColor GlowColor = FLinearColor(1.0f, 0.72f, 0.42f);

	/** Brightness of the glow. 0 turns it off */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Item|Glow", meta = (ClampMin = 0, Units = "cd"))
	float GlowIntensity = 4.0f;

	/** How far the glow reaches */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Item|Glow", meta = (ClampMin = 10, Units = "cm"))
	float GlowRadius = 220.0f;

private:

	/** True from the monster's death until somebody first touches the trophy */
	UPROPERTY(ReplicatedUsing = OnRep_Glowing)
	bool bGlowing = false;

	/** Server: turns the glow on or off for everyone */
	void SetGlowing(bool bNewGlowing);

	/** Every machine: shows or hides the glow */
	UFUNCTION()
	void OnRep_Glowing();
};

/** Glowing red eye of the light seeker (ALightSeekerMonster) */
UCLASS()
class DIMHALLOW_API ALightSeekerEyeItem : public AMonsterDropItem
{
	GENERATED_BODY()

public:

	/** Sets the mesh, icon and name */
	ALightSeekerEyeItem();
};

/** Milky eye of the light fearer (ALightFearMonster) */
UCLASS()
class DIMHALLOW_API ALightFearEyeItem : public AMonsterDropItem
{
	GENERATED_BODY()

public:

	/** Sets the mesh, icon and name */
	ALightFearEyeItem();
};

/** Torn ear of the sound seeker spider (ASoundSeekerMonster) */
UCLASS()
class DIMHALLOW_API ASpiderEarItem : public AMonsterDropItem
{
	GENERATED_BODY()

public:

	/** Sets the mesh, icon and name */
	ASpiderEarItem();
};

/** Rotting antler of the deer (AShotFearMonster) */
UCLASS()
class DIMHALLOW_API AShotFearAntlerItem : public AMonsterDropItem
{
	GENERATED_BODY()

public:

	/** Sets the mesh, icon and name */
	AShotFearAntlerItem();
};

/** Shard of the face clinger's mask. The mask can't be killed yet, so nothing drops this for now */
UCLASS()
class DIMHALLOW_API AFaceClingerShardItem : public AMonsterDropItem
{
	GENERATED_BODY()

public:

	/** Sets the mesh, icon and name */
	AFaceClingerShardItem();
};

/** Old santa hat of the kidnapper (AKidnapperMonster) */
UCLASS()
class DIMHALLOW_API AKidnapperHatItem : public AMonsterDropItem
{
	GENERATED_BODY()

public:

	/** Sets the mesh, icon and name */
	AKidnapperHatItem();
};
