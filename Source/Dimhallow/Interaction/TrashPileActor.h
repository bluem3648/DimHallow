#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interactable.h"
#include "MapGen/MapGenDirector.h"
#include "TrashPileActor.generated.h"

class ADimhallowCharacter;
class UAudioComponent;
class UInstancedStaticMeshComponent;
class USoundBase;
class UStaticMesh;
class UStaticMeshComponent;

/** What came out of a searched trash pile */
UENUM(BlueprintType)
enum class ETrashResult : uint8
{
	/** Not searched yet */
	None,
	Nothing,
	Item,
	/** A face clinger was hiding in it and jumps onto the searcher's face */
	Mask,
	/** The cans on it come down with a racket that calls monsters */
	Cans,
	/** Rats pour out. Only a scare */
	Rats
};

/**
 *  A pile of trash in the junkyard that can be searched once by holding E.
 *  More piles are placed in the level than are used: the server shows a random few each round and picks a look for each.
 *  The result is rolled when the search is done. Loose junk on top falls off with physics, on each machine on its own
 */
UCLASS()
class DIMHALLOW_API ATrashPileActor : public AActor, public IInteractable
{
	GENERATED_BODY()

	/** The pile itself */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UStaticMeshComponent> Pile;

public:

	ATrashPileActor();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual FText GetInteractionText_Implementation() const override;

	/** Server: the player starts digging. One player at a time */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category="Trash")
	bool StartSearchOnServer(ADimhallowCharacter* Character);

	/** Server: the player lets go. What was dug so far is lost */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category="Trash")
	void StopSearchOnServer(ADimhallowCharacter* Character);

	/** Server: ends the search with this result */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category="Trash")
	void FinishSearchOnServer(ADimhallowCharacter* Character, ETrashResult NewResult);

	/** Returns true if the pile is there this round */
	UFUNCTION(BlueprintPure, Category="Trash")
	bool IsInUse() const { return Look >= 0; }

	/** Returns what came out, or None if it was not searched yet */
	UFUNCTION(BlueprintPure, Category="Trash")
	ETrashResult GetResult() const { return Result; }

	/** Returns the player digging in it, or null */
	UFUNCTION(BlueprintPure, Category="Trash")
	ADimhallowCharacter* GetSearcher() const { return Searcher; }

	/** Returns how far the search is, from 0 to 1 */
	UFUNCTION(BlueprintPure, Category="Trash")
	float GetSearchProgress() const;

protected:

	/** Fewest and most piles used in one junkyard */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Trash", meta = (ClampMin = 0))
	FIntPoint PilesPerYard = FIntPoint(4, 6);

	/** Time E is held to search the pile */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Trash", meta = (ClampMin = 0.1, Units = "s"))
	float SearchTime = 5.0f;

	/** Farthest from the edge of the pile a player can be and go on searching */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Trash", meta = (ClampMin = 0, Units = "cm"))
	float SearchReach = 200.0f;

	/** Relative chance of finding an item */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Trash|Chance", meta = (ClampMin = 0))
	float ItemChance = 45.0f;

	/** Relative chance of finding nothing */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Trash|Chance", meta = (ClampMin = 0))
	float NothingChance = 25.0f;

	/** Relative chance of a face clinger */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Trash|Chance", meta = (ClampMin = 0))
	float MaskChance = 5.0f;

	/** Relative chance of falling cans */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Trash|Chance", meta = (ClampMin = 0))
	float CansChance = 13.0f;

	/** Relative chance of rats */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Trash|Chance", meta = (ClampMin = 0))
	float RatsChance = 12.0f;

	/** What an item find can be */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Trash|Chance")
	TArray<FMapGenItemEntry> Items;

	/** How far monsters hear the cans come down */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Trash|Cans", meta = (ClampMin = 0, Units = "cm"))
	float CansNoiseRadius = 5000.0f;

	/** Cans that come down on top of the loose junk */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Trash|Cans", meta = (ClampMin = 0))
	int32 CanCount = 16;

	/** Rats that pour out */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Trash|Rats", meta = (ClampMin = 0))
	int32 RatCount = 45;

	/** How fast the rats run */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Trash|Rats", meta = (ClampMin = 0, Units = "cm/s"))
	float RatSpeed = 330.0f;

	/** How long the rats are seen before they vanish in the dark */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Trash|Rats", meta = (ClampMin = 0.5, Units = "s"))
	float RatTime = 5.0f;

	/** Looks a pile can have */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Trash|Look")
	TArray<TObjectPtr<UStaticMesh>> PileMeshes;

	/** Loose junk lying on a pile */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Trash|Look")
	TArray<TObjectPtr<UStaticMesh>> LooseMeshes;

	/** Can that comes down in numbers */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Trash|Look")
	TObjectPtr<UStaticMesh> CanMesh;

	/** Poses of a running rat, played in turn */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Trash|Look")
	TArray<TObjectPtr<UStaticMesh>> RatPoses;

	/** Loose pieces on one pile */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Trash|Look", meta = (ClampMin = 0))
	int32 LooseCount = 9;

	/** Height left of a pile that was dug through */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Trash|Look", meta = (ClampMin = 0.1, ClampMax = 1))
	float SearchedHeight = 0.55f;

	/** Rummaging, repeated during the search */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Trash|Sound")
	TObjectPtr<USoundBase> RummageSound;

	/** The pile giving way when the search is done */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Trash|Sound")
	TObjectPtr<USoundBase> CollapseSound;

	/** Cans hitting the ground. One is picked at random for each clang */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Trash|Sound")
	TArray<TObjectPtr<USoundBase>> CanSounds;

	/** Rats squeaking as they pour out */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Trash|Sound")
	TArray<TObjectPtr<USoundBase>> RatSounds;

	/** How far the pile's sounds carry for players */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Trash|Sound", meta = (ClampMin = 0, Units = "cm"))
	float SoundRadius = 2500.0f;

private:

	/** Look of the pile, or -1 while it isn't used this round */
	UPROPERTY(ReplicatedUsing = OnRep_Look)
	int32 Look = -1;

	/** What came out */
	UPROPERTY(ReplicatedUsing = OnRep_Result)
	ETrashResult Result = ETrashResult::None;

	/** Player digging in it */
	UPROPERTY(ReplicatedUsing = OnRep_Searcher)
	TObjectPtr<ADimhallowCharacter> Searcher;

	/** Server time the search began */
	UPROPERTY(Replicated)
	double SearchStart = 0.0;

	UFUNCTION() void OnRep_Look();
	UFUNCTION() void OnRep_Result();
	UFUNCTION() void OnRep_Searcher();

	/** Server: the first pile of the yard picks which ones are used */
	void PickPiles();

	/** Server: rolls what comes out */
	ETrashResult RollResult() const;

	/** Server: puts a found item on the ground in front of the searcher */
	void DropItemFor(const ADimhallowCharacter* Character);

	/** Each machine: lays the loose junk on the pile */
	void LayLoosePieces();

	/** Each machine: lets a piece fall */
	void LetFall(UStaticMeshComponent* Piece, const FVector& Push);

	/** Each machine: adds one mesh without collision to this actor */
	UStaticMeshComponent* AddPiece(UStaticMesh* Mesh, const FTransform& Transform);

	/** Each machine: starts the rats running */
	void ReleaseRats();

	/** Each machine: plays a sound at the pile */
	UAudioComponent* PlayAt(USoundBase* Sound, float Volume, float Pitch) const;

	/** Server clock, the same on every machine */
	double ServerNow() const;

	/** Loose junk on the pile */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Loose;

	/** Where each loose piece rests, to shake it around while digging */
	TArray<FTransform> LooseRest;

	/** One running rat */
	struct FRat
	{
		FTransform Place;
		FVector Direction = FVector::ForwardVector;
		float Speed = 0.0f;
		float Phase = 0.0f;
		float Delay = 0.0f;
	};
	TArray<FRat> Rats;
	float RatClock = 0.0f;

	/** One per running pose, each holding every rat. A rat is drawn by the one whose pose it is in and shrunk to nothing in the others */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> RatMeshes;

	/** Each machine: makes the rat meshes ahead of time, unseen. Made on the spot, they would show up only after the rats are gone */
	void PrepareRats();

	/** Each machine: draws the rats where they are */
	void DrawRats();

	/** 0 while the pile stands, 1 once it has sunk after the search */
	float Sunk = 0.0f;

	/** Clangs still to be heard, and the time until the next */
	int32 ClangsLeft = 0;
	float NextClang = 0.0f;

	/** Seconds until the fallen junk stops moving for good */
	float SettleLeft = 0.0f;

	/** True once this machine has seen the pile unsearched, so a late joiner doesn't replay the result */
	bool bSeenWhole = false;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> RummageAudio;

	/** When the rummaging sound is started again on this machine if the search still goes on */
	float NextRummage = 0.0f;
};
