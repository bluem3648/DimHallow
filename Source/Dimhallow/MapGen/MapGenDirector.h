// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "MapGenModuleSet.h"
#include "MapGenDirector.generated.h"

class AItemBase;
class APawn;
class ULevelStreamingDynamic;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnMapGenReady, int32, Seed);

/** Result of assigning one slot. Also the source data for the map UI */
USTRUCT(BlueprintType)
struct FMapGenSlotAssignment
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="MapGen")
	int32 SlotIndex = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="MapGen")
	FName ModuleId;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="MapGen")
	EMapGenModuleRole Role = EMapGenModuleRole::Normal;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="MapGen")
	EMapGenSlotSize Size = EMapGenSlotSize::S;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="MapGen")
	FTransform Transform;

	/** Index into the module set, used to spawn the level */
	int32 ModuleIndex = INDEX_NONE;
};

/** Debug: a module forced into one slot, or the slot forced empty when ModuleId is None */
USTRUCT(BlueprintType)
struct FMapGenSlotOverride
{
	GENERATED_BODY()

	/** SlotIndex of the anchor slot */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="MapGen")
	int32 SlotIndex = 0;

	/** Id of the module to put there, or None to leave the slot empty */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="MapGen")
	FName ModuleId;
};

/** One row of the item table used by AMapGenItemArea */
USTRUCT(BlueprintType)
struct FMapGenItemEntry
{
	GENERATED_BODY()

	/** Item to leave in the area */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="MapGen")
	TSubclassOf<AItemBase> ItemClass;

	/** Relative chance against the other rows */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="MapGen", meta = (ClampMin = 0))
	float Weight = 1.0f;
};

/**
 *  Assigns modules to the anchor slots of the level from a seed and spawns them as Level Instances.
 *  The same seed always gives the same layout, so only the seed has to be shared between players.
 */
UCLASS()
class DIMHALLOW_API AMapGenDirector : public AActor
{
	GENERATED_BODY()

public:

	/** Modules to choose from */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="MapGen")
	TObjectPtr<UMapGenModuleSet> ModuleSet;

	/** Seed to generate with. 0 picks a random seed when the game starts */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="MapGen")
	int32 Seed = 0;

	/** Share of the non-required slots left empty (filled with forest later) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="MapGen", meta = (ClampMin = 0, ClampMax = 1))
	float EmptySlotRatio = 0.25f;

	/** Lower bound on placed modules, required ones included, however high EmptySlotRatio is */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="MapGen", meta = (ClampMin = 0))
	int32 MinModuleCount = 6;

	/** Number of escape exits to place */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="MapGen|Required", meta = (ClampMin = 0))
	int32 ExitCount = 1;

	/** Number of generators to place */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="MapGen|Required", meta = (ClampMin = 0))
	int32 GeneratorCount = 3;

	/**
	 *  The first shelter is where the round starts (its start lift carries the players up), so it avoids slots closer than
	 *  this to an exit. If no slot is far enough, the farthest one is used. The separate start module went into the shelter on 12/19
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="MapGen|Required", meta = (ClampMin = 0, Units = "cm"))
	float StartMinExitDistance = 40000.0f;

	/**
	 *  Number of shelters to place. They go in after the generators, one at a time, each kept away from the others. One per map since the 12/15 meeting.
	 *  At most one: every shelter carries the start lift, its start points and the starting item chests, so a second one would split the players
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="MapGen|Required", meta = (ClampMin = 0, ClampMax = 1))
	int32 ShelterCount = 1;

	/**
	 *  How far apart shelters must stand. Only slots this far from the shelters already placed are considered; if the
	 *  layout offers none, the farthest free slot is taken instead and a warning is logged
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="MapGen|Required", meta = (ClampMin = 0, Units = "cm"))
	float ShelterMinSelfDistance = 25000.0f;

	/**
	 *  How near a generator a shelter should end up, so the shop and the safe zone are near the work. Of the slots far
	 *  enough from the other shelters a shelter always takes the one nearest a generator, so this only decides when the
	 *  result is reported as too far: a warning here means the slots are spread too thin to keep both rules
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="MapGen|Required", meta = (ClampMin = 0, Units = "cm"))
	float ShelterMaxGeneratorDistance = 30000.0f;

	/** Number of corpse lift modules placed while the room has them turned on in the lobby. They go in after the shelters, into slots of their own grade */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="MapGen|Corpse Lifts", meta = (ClampMin = 0, ClampMax = 4))
	int32 CorpseLiftCount = 2;

	/**
	 *  How far from the best a set of corpse lift slots may fall and still be drawn. A set scores the shortest of its distances to the
	 *  shelters and between its own slots; every set scoring at least this share of the best scoring one is drawn from by the seed,
	 *  so the lifts are always far out but not in the same spots every time
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="MapGen|Corpse Lifts", meta = (ClampMin = 0, ClampMax = 1))
	float CorpseLiftScoreShare = 0.8f;

	/** Returns true if this layout places corpse lift modules */
	bool HasCorpseLiftModules() const { return bCorpseLiftModules; }

	/** Server, before BeginPlay: overrides the lobby setting for corpse lift modules, such as in tests */
	void SetCorpseLiftModules(bool bOn) { bCorpseLiftModules = bOn; }

	/** Half size of the whole play area around the director, edge field included. The field map draws this area */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="MapGen|Field Map", meta = (Units = "cm"))
	FVector2D MapHalfSize = FVector2D(50000.0f, 50000.0f);

	/** Width of the open field along the edge of the play area, dotted on the field map */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="MapGen|Field Map", meta = (ClampMin = 0, Units = "cm"))
	float MapFieldBand = 4000.0f;

	/** Name written on the field map's title ribbon */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="MapGen|Field Map")
	FText MapName = NSLOCTEXT("FieldMap", "DefaultMapName", "어두운 숲");

	/** Name of a placed module on the field map, or empty if it is left off (forest, clearing). See FMapGenModuleEntry::MapLabel */
	FText GetModuleMapLabel(const FMapGenSlotAssignment& Assignment) const;

	/** Kind of a placed module, the name of the folder its level is in (Cabin, Clearing, Forest...), or None */
	FName GetModuleKind(const FMapGenSlotAssignment& Assignment) const;

	/** If true, the server generates on BeginPlay and clients follow the replicated seed */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="MapGen")
	bool bGenerateOnBeginPlay = true;

	/** Items left in the AMapGenItemArea boxes of the placed modules. Every area draws one entry from here (or nothing, see EmptyWeight) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="MapGen|Items")
	TArray<FMapGenItemEntry> ItemTable;

	/** Weight of drawing nothing, compared against the ItemTable weights. Higher leaves more areas empty */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="MapGen|Items", meta = (ClampMin = 0))
	float EmptyWeight = 140.0f;

	/**
	 *  If true, generator batteries are left in item areas before the ItemTable draw. Off since generators became a commission (2026-12-19):
	 *  taking the generator commission sends the batteries up the shelter's start lift instead
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="MapGen|Items")
	bool bScatterBatteries = false;

	/** Battery the generators need, left in item areas before the ItemTable draw when bScatterBatteries is on. None turns batteries off */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="MapGen|Items")
	TSubclassOf<AItemBase> BatteryItemClass;

	/** Batteries placed beyond one per generator, so losing one is not the end of the round. The generators are counted in the loaded map, so more generators get more batteries */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="MapGen|Items", meta = (ClampMin = 0))
	int32 SpareBatteries = 1;

	/** One set of starting equipment for the whole team, spread over the start module's bStartingItems areas */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="MapGen|Items")
	TArray<TSubclassOf<AItemBase>> StartingItems;

	/** Monster kinds to pick from. Each kind gets at least MonsterMinPerKind (if the monster manager's InitialMonsterCount allows), the rest are random kinds */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="MapGen|Monsters")
	TArray<TSubclassOf<class AMonsterBase>> MonsterClasses;

	/** 세울 조우 디렉터 클래스. 생성자에서 기본값을 넣습니다 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="MapGen|Monsters")
	TSubclassOf<class AEncounterDirector> EncounterDirectorClass;

	/** Monsters of every kind always placed; the rest of the monster manager's InitialMonsterCount are random kinds */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="MapGen|Monsters", meta = (ClampMin = 0))
	int32 MonsterMinPerKind = 3;

	/** How many of them are put near a placed module (not the start), one module each in random order; the rest go anywhere */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="MapGen|Monsters", meta = (ClampMin = 0))
	int32 ModuleMonsterCount = 8;

	/** How far outside a module's edge a monster near it is put, from nearest to farthest */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="MapGen|Monsters", meta = (Units = "cm"))
	FVector2D ModuleMonsterGap = FVector2D(500.0f, 3000.0f);

	/** Whether the meshes inside modules (buildings, props, floors) take the ground decals placed in them. Off, only the forest ground does,
	 *  so dirt and mud don't smear up the walls and props standing in the decal's box */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="MapGen|Modules")
	bool bModuleMeshesReceiveDecals = false;

	/** Monsters are never put closer than this to the start module */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="MapGen|Monsters", meta = (ClampMin = 0, Units = "cm"))
	float MonsterMinStartDistance = 15000.0f;

	/** Monsters are kept at least this far apart */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="MapGen|Monsters", meta = (ClampMin = 0, Units = "cm"))
	float MonsterMinSpacing = 3000.0f;

	/** Half size of the square, around the map centre, where monsters anywhere may be put (inside the edge field) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="MapGen|Monsters", meta = (ClampMin = 0, Units = "cm"))
	float MonsterAreaHalfSize = 46000.0f;

	/** Monsters put anywhere stay within this distance of the centre of some module, so they stand where players walk
	 *  instead of in the empty rim of the map. 0 lets them stand anywhere in the area */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="MapGen|Monsters", meta = (ClampMin = 0, Units = "cm"))
	float MonsterMaxModuleDistance = 9000.0f;

	/** A spot is used only if the body can move this far in at least 6 of 8 directions, so monsters do not start wedged between trees or walls */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="MapGen|Monsters", meta = (ClampMin = 0, Units = "cm"))
	float MonsterClearance = 200.0f;

		/** Random spots tried per monster before giving up on it */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="MapGen|Monsters", meta = (ClampMin = 1))
	int32 MonsterSpawnTries = 80;

	/** Usable spots gathered per monster before choosing; it goes to the one farthest from the monsters already placed and the start,
	 *  so monsters spread out evenly. 1 takes the first usable spot */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="MapGen|Monsters", meta = (ClampMin = 1))
	int32 MonsterSpawnCandidates = 16;

	/** The round's time limit: seconds after everyone has loaded before more monsters start coming near the players. 0 turns it off */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="MapGen|Overtime", meta = (ClampMin = 0, Units = "s"))
	float OvertimeStart = 900.0f;

	/** Once past the time limit, one more monster comes near a random player this often */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="MapGen|Overtime", meta = (ClampMin = 5, Units = "s"))
	float OvertimeSpawnInterval = 90.0f;

	/** Most monsters the time limit adds in one round */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="MapGen|Overtime", meta = (ClampMin = 0))
	int32 OvertimeMaxMonsters = 10;

	/** How far from the chosen player an added monster appears: out of sight in the dark, close enough to find them */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="MapGen|Overtime", meta = (Units = "cm"))
	FVector2D OvertimeSpawnDistance = FVector2D(5000.0f, 8000.0f);

	/** Monsters the time limit has added so far this round */
	int32 GetOvertimeSpawned() const { return OvertimeSpawned; }

	/** Server: adds one monster near a random player right away, as the time limit does. Returns false if no spot was found */
	bool SpawnOvertimeMonster();

	/**
	 *  Server, debug: call before BeginPlay. Generates with InSeed (0 random), puts the overridden modules in their slots,
	 *  shows each slot's name and module above it on every machine, and optionally places no monsters
	 */
	void SetDebugLayout(int32 InSeed, const TArray<FMapGenSlotOverride>& Overrides, bool bInNoMonsters);

	/** Debug: modules forced into slots */
	const TArray<FMapGenSlotOverride>& GetSlotOverrides() const { return SlotOverrides; }

protected:

	/** Debug: modules forced into slots, applied on top of the seeded layout. Replicated so clients build the same map */
	UPROPERTY(Replicated)
	TArray<FMapGenSlotOverride> SlotOverrides;

	/** Debug: shows each slot's name and module above it once the map is ready */
	UPROPERTY(Replicated)
	bool bShowSlotLabels = false;

	/** Debug, server: places no monsters and no encounter director */
	bool bDebugNoMonsters = false;

	/** Whether this layout places CorpseLiftCount corpse lift modules. The server takes it from the room's lobby setting; replicated so clients build the same map */
	UPROPERTY(Replicated)
	bool bCorpseLiftModules = false;

	/** Server: whether the open room has corpse lift modules turned on, or the -CorpseLiftModules=0/1 command line in development builds */
	bool ReadCorpseLiftSetting() const;

	/** Debug: replaces the seeded choice of every overridden slot in Result */
	void ApplySlotOverrides(TArray<FMapGenSlotAssignment>& Result, const TArray<class AMapGenAnchorSlot*>& Slots) const;

	/** Debug: turns the slot labels on, standing up high above each slot, with the module placed there */
	void ShowSlotLabels();

	/** Monsters the time limit has added so far */
	int32 OvertimeSpawned = 0;

	/** Checks the time limit every few seconds on the server */
	FTimerHandle OvertimeTimer;

	/** Server: adds the next monster once its time has come */
	void UpdateOvertime();

	/** Server: true if a monster of this size can stand at the spot (flat landscape, room around it). The ground point goes in OutLocation */
	bool FindMonsterGround(const FVector& Candidate, float Radius, float HalfHeight, FVector& OutLocation) const;

	/** Seed of the current layout. Replicated so clients build the same map */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, ReplicatedUsing = OnRep_ActiveSeed, Category="MapGen")
	int32 ActiveSeed = 0;

	/** Current layout */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category="MapGen")
	TArray<FMapGenSlotAssignment> Assignments;

	/** Streamed module levels spawned in game */
	UPROPERTY(Transient)
	TArray<TObjectPtr<ULevelStreamingDynamic>> SpawnedLevels;

	/** Items spawned by the server for the current layout */
	UPROPERTY(Transient)
	TArray<TObjectPtr<AActor>> SpawnedItems;

	/** Transient Level Instance actors spawned for the editor preview */
	UPROPERTY(Transient)
	TArray<TObjectPtr<AActor>> PreviewActors;

	/** If true, OnMapReady has fired for the current layout */
	bool bReadyBroadcast = false;

	/** Server: player pawns already moved onto a start point */
	TSet<TWeakObjectPtr<APawn>> StartedPlayers;

	/** Server: start point the next player takes */
	int32 NextStartPoint = 0;

	/** Server: watches for player pawns spawned after the map became ready */
	FDelegateHandle ActorSpawnedHandle;

public:

	/** Fires once on every machine when all modules of the current layout are loaded and visible */
	UPROPERTY(BlueprintAssignable, Category="MapGen")
	FOnMapGenReady OnMapReady;

	/** Returns the director placed in the world, if any */
	static AMapGenDirector* Find(const UWorld* World);

	/** True once the seed is known and every streamed module is visible. Clients stay false until the seed replicates */
	UFUNCTION(BlueprintPure, Category="MapGen")
	bool IsMapReady() const;

	/** Debug, server: true while this layout is played without monsters */
	bool IsWithoutMonsters() const { return bDebugNoMonsters; }

	/** Constructor */
	AMapGenDirector();

	/** Computes the layout for a seed without spawning anything */
	UFUNCTION(BlueprintCallable, Category="MapGen")
	TArray<FMapGenSlotAssignment> ComputeAssignments(int32 InSeed) const;

	/** Clears the current layout, then computes and spawns the layout for a seed */
	UFUNCTION(BlueprintCallable, Category="MapGen")
	void Generate(int32 InSeed);

	/** Removes all spawned modules */
	UFUNCTION(BlueprintCallable, Category="MapGen")
	void Clear();

	/** Returns the current layout */
	UFUNCTION(BlueprintPure, Category="MapGen")
	const TArray<FMapGenSlotAssignment>& GetAssignments() const { return Assignments; }

	/** Returns the seed of the current layout */
	UFUNCTION(BlueprintPure, Category="MapGen")
	int32 GetActiveSeed() const { return ActiveSeed; }

	/** Editor: spawns a preview of the layout for Seed (a random seed if Seed is 0) */
	UFUNCTION(CallInEditor, Category="MapGen")
	void GeneratePreview();

	/** Editor: removes the preview */
	UFUNCTION(CallInEditor, Category="MapGen")
	void ClearPreview();

protected:

	/** Gameplay initialization */
	virtual void BeginPlay() override;

	/** Gameplay cleanup */
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Replication setup */
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Clients rebuild the layout when the seed arrives */
	UFUNCTION()
	void OnRep_ActiveSeed();

	/** Spawns the modules in Assignments */
	void SpawnAssignments();

	/** Called by each streamed module when it becomes visible */
	UFUNCTION()
	void HandleModuleShown();

	/** Stops the meshes of the streamed modules that are visible from taking decals, unless bModuleMeshesReceiveDecals */
	void StopModuleMeshDecals();

	/** Fires OnMapReady once the layout is ready */
	void CheckReady();

	/** Server: draws from ItemTable (with EmptyWeight for nothing) for every item area of the placed modules, and lays out StartingItems */
	void SpawnItems();

	/** The module an item area's seed key belongs to, or null */
	const struct FMapGenModuleEntry* FindModuleOfKey(const FString& SeedKey) const;

	/** Server: puts MonsterCount monsters on the map, ModuleMonsterCount of them near placed modules, none near the start */
	void SpawnMonsters();

	/** 서버: 괴물 배치가 끝난 뒤 조우 디렉터를 세우고 괴물을 놓을 수 있는 영역을 넘깁니다 */
	void SpawnEncounterDirector();

	/** Server: lays out StartingItems over the bStartingItems areas */
	void SpawnStartingItems(const TArray<class AMapGenItemArea*>& Areas);

	/** Server: moves every player pawn not yet started onto the start points */
	void MovePlayersToStart();

	/** Server: moves one player pawn onto the next start point. Returns false if there is no start point */
	bool MovePlayerToStart(APawn* Pawn);

	/** Server: has the game mode lay out the player's bought items in front of their pawn, once it stands at its start */
	void GrantBoughtItems(APawn* Pawn) const;

	/** Server: catches player pawns that spawn after the map is ready */
	void HandleActorSpawned(AActor* Actor);
};
