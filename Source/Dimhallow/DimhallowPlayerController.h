// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "Match/RoundSummary.h"
#include "DimhallowPlayerState.h"
#include "DimhallowPlayerController.generated.h"

class UInputMappingContext;
class UUserWidget;
class AMonsterBase;

/**
 *  Simple first person Player Controller
 *  Manages the input mapping context.
 *  Overrides the Player Camera Manager class.
 */
UCLASS(abstract, config="Game")
class DIMHALLOW_API ADimhallowPlayerController : public APlayerController
{
	GENERATED_BODY()
	
public:

	/** Constructor */
	ADimhallowPlayerController();
    UFUNCTION(Exec) void TestDown();
    UFUNCTION(Server, Reliable) void ServerTestDown();
	/** Development only: opens the Tab menu and the settings popup, for checking the layout. */
	UFUNCTION(Exec) void TestOpenSettings();
	/** Development only: opens or closes the Esc menu, since Esc ends play in the editor. */
	UFUNCTION(Exec) void TestEscapeMenu();
	/** Development only: puts an item, such as Shotgun for BP_Item_Shotgun, in the player's hands. */
	UFUNCTION(Exec) void TestGiveItem(const FString& ItemName);
	UFUNCTION(Server, Reliable) void ServerTestGiveItem(const FString& ItemName);
	/** Development only: reloads the item in the player's hands, like pressing R. */
	UFUNCTION(Exec) void TestReload();
	/** Development only: uses the item in the player's hands once, like clicking, such as holding up or folding the map. */
	UFUNCTION(Exec) void TestUseItem();
	/** Development only: presses the use button through the real input path, with all its checks (lobby, knocked down, ...) */
	UFUNCTION(Exec) void TestClick();

	/** Development only: holds this player's punch pose Seconds in (negative lets it play) */
	UFUNCTION(Exec)
	void TestPunchPose(float Seconds);
	/** Development only: holds the use button on the item in hand for Seconds, then lets go */
	UFUNCTION(Exec) void TestHoldUse(float Seconds);
	/** Development only: toggles an orbit camera around your own third person body. Mouse look turns it; the optional numbers set the distance in cm
	 *  and where the camera starts round the body (180 in front, 90 or 270 at the side) */
	UFUNCTION(Exec) void TestThirdPerson(float Distance = 0.0f, float Yaw = 180.0f);
	/** Development only: turns your view to the item in the nearest other player's hand, or to their body if they hold nothing, to check how it looks to others */
	UFUNCTION(Exec) void TestLookAtPlayer();
	/** Development only: interacts with whatever you are looking at, like pressing E. */
	UFUNCTION(Exec) void TestInteract();
	/** Development only: holds (1) or lets go of (0) the grab button on whatever you are looking at, like right click */
	UFUNCTION(Exec) void TestGrab(int32 bHold = 1);
	/** Development only: drops the item in hand, like tapping G */
	UFUNCTION(Exec) void TestDrop();
	/** Development only: grabs or lets go of the nearest monster body, like pressing E on it (host only) */
	UFUNCTION(Exec) void TestDragCorpse();
	/** Development only: moves the held item in the third-person hand by this much in item space, on top of its own setting */
	UFUNCTION(Exec) void TestGripShift(float X, float Y, float Z);
	/** Development only: walks the player to the corpse lift and presses it, like pressing E on it (host only) */
	UFUNCTION(Exec) void TestCorpseLift();
	/** Development only: fills the haunt gauge of the well nearest you, so its ghost wakes now. With no well left to wake, winds the nearest rope all the way up instead, to test saving a hanging player. Host only */
	UFUNCTION(Exec) void TestWellGhost();
	/** Development only: sets how far the rope of the well nearest you hangs. 0 winds it all the way up, so its treasure crate drops and opens. Host only */
	UFUNCTION(Exec) void TestWellCrate(float Length = 0.0f);
	/** Development only: adds an item to the team's bought items, such as Radio for BP_Item_Radio, as if bought at the shop. It appears from the next start of a game map */
	UFUNCTION(Exec) void TestBuy(const FString& ItemName, int32 Count = 1);
	UFUNCTION(Server, Reliable) void ServerTestBuy(const FString& ItemName, int32 Count);
	/** Development only: adds money to the room, or takes it away with a negative amount */
	UFUNCTION(Exec) void TestGiveMoney(int32 Amount);
	UFUNCTION(Server, Reliable) void ServerTestGiveMoney(int32 Amount);
	/** Development only: records your items in the room, empties your inventory, then gives the recorded items back,
	 *  as happens between maps */
	UFUNCTION(Exec) void TestLoadoutRoundTrip();
	/** Development only, host: leaves the lobby for the picked map at once, as the lift does once everyone is aboard */
	UFUNCTION(Exec) void TestDepart();
	/** Development only, host: gives up the round and brings everyone back to the lobby, as the menu button does */
	UFUNCTION(Exec) void TestGiveUp();
	/** Development only, host: brings everyone back to the lobby with the round undone, money and items as they were before it */
	UFUNCTION(Exec) void TestLeaveKeep();
	/** Development only: logs what you carry, with upgrade levels, and the room's money and lost rounds in a row */
	UFUNCTION(Exec) void TestLogItems();
	/** Development only: raises the item in your hand one upgrade level, free */
	UFUNCTION(Exec) void TestUpgradeHeld();
	UFUNCTION(Server, Reliable) void ServerTestUpgradeHeld();
	UFUNCTION(Server, Reliable) void ServerTestLogItems();
	UFUNCTION(Server, Reliable) void ServerTestLoadoutRoundTrip();
	/** Development only: counts money towards the round's quota as if it had been sold, which sends up the keycard once it is filled */
	UFUNCTION(Exec) void TestQuota(int32 Amount);
	UFUNCTION(Server, Reliable) void ServerTestQuota(int32 Amount);
	/** Development only: picks an inventory slot (0-based) as the number keys do */
	UFUNCTION(Exec) void TestSelectSlot(int32 SlotIndex);
	/** Development only: the server hears this player's microphone at Decibels (0 is the loudest), as if they spoke that loud */
	UFUNCTION(Exec) void TestVoiceDecibels(float Decibels);
	/** Development only: logs every player's hidden fear (0 calm to 100), and sets this player's own to Value when it is 0 or more */
	UFUNCTION(Exec) void TestFear(float Value = -1.0f);
	/** Development only: the nearest monster grabs this player for an execution for Seconds, then lets go (nothing else happens) */
	UFUNCTION(Exec) void TestGrabbed(float Seconds = 2.0f);
	UFUNCTION(Server, Reliable) void ServerTestFear(float Value);
	/** Development only: adds a made-up 1.5 s "sentence" to this machine's voice recorder, as if the player had said it */
	UFUNCTION(Exec) void TestMimicFake();
	/** Development only: this player's character repeats one of their sentences now (the fear symptom) */
	UFUNCTION(Exec) void TestMimic();
	UFUNCTION(Server, Reliable) void ServerTestMimic();
	/** Development only: this player shows a fear symptom now. 0 voice mimic, 1 hallucination, 2 scream, 3 wrong way, 4 strange motion, 5 teammate as monster */
	UFUNCTION(Exec) void TestSymptom(int32 Symptom);
	UFUNCTION(Server, Reliable) void ServerTestSymptom(int32 Symptom);
	/** Development only: reports a sub-mission event (ItemSold, CorpseSold, MonsterKilled, GeneratorRepaired) Amount times, and logs the missions */
	UFUNCTION(Exec) void TestSubMission(FName Event = NAME_None, int32 Amount = 1);
	UFUNCTION(Server, Reliable) void ServerTestSubMission(FName Event, int32 Amount);
	/** Development only: takes the commission at Index from anywhere, or gives up the one in progress with -1 */
	UFUNCTION(Exec) void TestCommission(int32 Index = 0);
	UFUNCTION(Server, Reliable) void ServerTestCommission(int32 Index);

	/** Takes the commission at Index (ARoundState::SubMissions) for the team. The pawn must stand by a commission terminal */
	UFUNCTION(Server, Reliable) void ServerAcceptSubMission(int32 Index);
	/** Gives up the team's commission in progress. The pawn must stand by a commission terminal */
	UFUNCTION(Server, Reliable) void ServerAbandonSubMission();
	/** Server: returns true if this player's pawn can use a commission terminal now */
	bool CanUseCommissionTerminal() const;
	UFUNCTION(Server, Reliable) void ServerTestVoiceDecibels(float Decibels);

	/** Development only: puts the escape keycard into the exit's control box */
	UFUNCTION(Exec) void TestInsertKeycard();
	UFUNCTION(Server, Reliable) void ServerTestInsertKeycard();
	/** Development only: brings the next time-limit monster near a random player now */
	UFUNCTION(Exec) void TestOvertimeMonster();
	UFUNCTION(Server, Reliable) void ServerTestOvertimeMonster();
	/** Development only: powers up every generator on the map. */
	UFUNCTION(Exec) void TestPowerGenerators();
	UFUNCTION(Server, Reliable) void ServerTestPowerGenerators();
	/** Development only: moves you to the nearest generator that isn't running yet and starts repairing it, like pressing E there. If it has no battery yet you are only moved there */
	UFUNCTION(Exec) void TestRepairGenerator();
	UFUNCTION(Server, Reliable) void ServerTestRepairGenerator();
	/** Test: puts the battery in my hands into the nearest generator that has none, as if E were pressed on its control box */
	UFUNCTION(Exec) void TestInsertBattery();
	UFUNCTION(Server, Reliable) void ServerTestInsertBattery();
	/** Test: puts batteries on the ground in front of me, side by side, to pick up with E */
	UFUNCTION(Exec) void TestSpawnBattery(int32 Count = 1);
	UFUNCTION(Server, Reliable) void ServerTestSpawnBattery(int32 Count);
	/** Development only: fails a skill check on the generator you are repairing, to see the sparks and the flinch. */
	UFUNCTION(Exec) void TestFailGenerator();
	UFUNCTION(Server, Reliable) void ServerTestFailGenerator();
	/** Development only: moves you to the exit. Onto the lift facing its button once the lift is up (then TestInteract sends it down),
	 *  otherwise beside the closed hatch. */
	UFUNCTION(Exec) void TestGoToExit();
	/** Development only: escapes at once, as if the exit lift had left with the player on it. */
	UFUNCTION(Exec) void TestEscape();
	UFUNCTION(Server, Reliable) void ServerTestEscape();
	UFUNCTION(Server, Reliable) void ServerTestGoToExit();
	/** Development only: moves you to the edge of a module placed this round, facing it. Name is the module Id, such as Cabin, Shelter
	 *  or Generator; a start such as Forest matches Forest_S/M/L. Number picks which one when there are several, from 1.
	 *  Doesn't move you if this round has no such module, and lists the modules it has */
	UFUNCTION(Exec) void TestGoToModule(const FString& Name = TEXT(""), int32 Number = 1);
	UFUNCTION(Server, Reliable) void ServerTestGoToModule(const FString& Name, int32 Number);
	/** Development only: brings a monster, such as ShotFear, LightFear, LightSeeker or SoundSeeker, to the ground the given distance in front of you in cm,
	 *  facing you. 1 for bRemoveOthers clears every other monster away */
	UFUNCTION(Exec) void TestSpawnMonster(const FString& Kind, float Distance = 1500.0f, bool bRemoveOthers = false);
	/** Development only: TestSpawnMonster for the deer */
	UFUNCTION(Exec) void TestSpawnShotFear(float Distance = 1500.0f, bool bRemoveOthers = false) { TestSpawnMonster(TEXT("ShotFear"), Distance, bRemoveOthers); }
	/** Development only: TestSpawnMonster for the light fearing monster */
	UFUNCTION(Exec) void TestSpawnLightFear(float Distance = 1500.0f, bool bRemoveOthers = false) { TestSpawnMonster(TEXT("LightFear"), Distance, bRemoveOthers); }
	/** Development only: TestSpawnMonster for the light seeking monster */
	UFUNCTION(Exec) void TestSpawnLightSeeker(float Distance = 1500.0f, bool bRemoveOthers = false) { TestSpawnMonster(TEXT("LightSeeker"), Distance, bRemoveOthers); }
	/** Development only: TestSpawnMonster for the spider */
	UFUNCTION(Exec) void TestSpawnSoundSeeker(float Distance = 1500.0f, bool bRemoveOthers = false) { TestSpawnMonster(TEXT("SoundSeeker"), Distance, bRemoveOthers); }
	/** Development only: TestSpawnMonster for the kidnapper, further off than the others since it sees and runs so far */
	UFUNCTION(Exec) void TestSpawnKidnapper(float Distance = 4000.0f, bool bRemoveOthers = false) { TestSpawnMonster(TEXT("Kidnapper"), Distance, bRemoveOthers); }
	/** Development only: same as TestSpawnKidnapper */
	UFUNCTION(Exec) void TestSpawnSanta(float Distance = 4000.0f, bool bRemoveOthers = false) { TestSpawnKidnapper(Distance, bRemoveOthers); }
	/** Development only: removes every monster from the map */
	UFUNCTION(Exec) void TestClearMonsters() { TestSpawnMonster(TEXT("__none__"), 0.0f, true); }

	/** Development only: digs a square hole HalfSize wide each way in the terrain at X, Y on this machine, as a lift does, to check the terrain material's cut slots */
	UFUNCTION(Exec) void TestGroundCut(float X, float Y, float HalfSize = 150.0f);

	/** Development only, host: turns the room's corpse lift modules out in the woods on (1) or off (0), as the lobby map monitor does */
	UFUNCTION(Exec) void TestCorpseLiftModules(int32 bOn);
	/** Development only, host: turns the room's monster drops on (1) or off (0), as the lobby map monitor does */
	UFUNCTION(Exec) void TestMonsterDrops(int32 bOn);
	/** Development only: opens the lobby map monitor full size for this player, as pressing the interaction key on it does */
	UFUNCTION(Exec) void TestMapMonitor();
	/** Development only, host: after Delay seconds, Rounds times brings the kidnapper 15 m in front, shoots it as this player 0.5 s later,
	 *  and logs how far it gets from where it was shot each second ([Test] SantaShotFlee). For tuning how far a shot sends it */
	UFUNCTION(Exec) void TestSantaShotFlee(int32 Rounds = 3, float Delay = 0.0f);
	/** Development only: one round of TestSantaShotFlee; Step counts the half seconds since the santa was brought */
	void RunSantaShotFleeStep(int32 RoundsLeft, int32 Step);
	/** Development only: the santa being measured and where it was shot */
	TWeakObjectPtr<AMonsterBase> SantaFleeTest;
	FVector SantaFleeStart = FVector::ZeroVector;
	FTimerHandle SantaFleeTimer;
	/** Development only: puts a face clinger on your face at once (1: on the nearest other player instead), making one next to you if there is none */
	UFUNCTION(Exec) void TestClingMask(int32 bOnOther = 0);
	UFUNCTION(Server, Reliable) void ServerTestClingMask(bool bOnOther);
	/** Development only: starts pulling the face clinger off the nearest teammate wearing one, or with 0 lets go, like holding and releasing E.
	 *  With 2, on the host, the nearest teammate starts pulling the mask off the host's own face instead */
	UFUNCTION(Exec) void TestPullMask(int32 bHold = 1);
	/** Development only: starts the encounter harness in a test level. Builds the zone graph, spawns Dummies test players
	 *  and shows the map from above as squares. 0 for Dummies spawns none, -1 turns the harness off */
	UFUNCTION(Exec) void TestEncounter(int32 Dummies = 2);
	/** Development only: the orthographic view from above on its own. Width is the span in metres, 0 turns it off */
	UFUNCTION(Exec) void TestEncounterTopDown(float WidthMetres = 1000.0f);
	UFUNCTION(Server, Reliable) void ServerTestEncounter(int32 Dummies);
	UFUNCTION(Server, Reliable) void ServerTestSpawnMonster(const FString& Kind, float Distance, bool bRemoveOthers);

	// 로비와 게임 맵에서 공통으로 사용하는 메뉴입니다.
	void ToggleMultiplayerMenu();

	/** Opens or closes the field map with M on a generated map. Everyone has it; it takes no inventory slot */
	void ToggleFieldMap();

	/** Closes the field map if it is open */
	void CloseFieldMap();

	/** Field map on this player's screen while open */
	UPROPERTY(Transient) TObjectPtr<class UFieldMapWidget> FieldMap;
	UFUNCTION(Server, Reliable) void ServerSetMenuOpen(bool bOpen);

	/** Opens or closes the Esc menu (resume, settings, leave). Esc closes the Tab menu instead while it is open */
	void ToggleEscapeMenu();

	/** Opens the screen and graphics settings over the Tab or Esc menu. */
	void OpenSettings();
	/** Closes the settings popup and gives focus back to the Tab or Esc menu if one is open. */
	void CloseSettings();

	/** Development only: shows the results screen with made-up numbers, to check its layout. */
	UFUNCTION(Exec) void TestShowResults(bool bVictory = true);

	/** Server to owner: the summary of the round that just ended, kept until the lobby shows it. */
	UFUNCTION(Client, Reliable) void ClientReceiveRoundSummary(const FRoundSummary& Summary);
	/** Shows the results screen over the lobby and gives it the mouse. */
	void ShowRoundResults(const FRoundSummary& Summary);
	/** Closes the results screen and gives control back. */
	void CloseRoundResults();
	/** Whether the results screen is up. */
	bool IsShowingRoundResults() const { return bRoundResultsOpen; }


	/** Tells the server once that this player finished loading the current map. */
	void ReportLoadingReady();
	/** Server: whether this player finished loading the current map. */
	bool IsLoadingReady() const { return bLoadingReady; }

protected:

	/** Input Mapping Contexts */
	UPROPERTY(EditAnywhere, Category="Input|Input Mappings")
	TArray<UInputMappingContext*> DefaultMappingContexts;

	/** Input Mapping Contexts */
	UPROPERTY(EditAnywhere, Category="Input|Input Mappings")
	TArray<UInputMappingContext*> MobileExcludedMappingContexts;

	/** Mobile controls widget to spawn */
	UPROPERTY(EditAnywhere, Category="Input|Touch Controls")
	TSubclassOf<UUserWidget> MobileControlsWidgetClass;

	/** Pointer to the mobile controls widget */
	UPROPERTY()
	TObjectPtr<UUserWidget> MobileControlsWidget;

	/** If true, the player will use UMG touch controls even if not playing on mobile platforms */
	UPROPERTY(EditAnywhere, Config, Category = "Input|Touch Controls")
	bool bForceTouchControls = false;

	/** Gameplay initialization */
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	virtual void PawnLeavingGame() override;
	// WBP_LobbyMenu를 Designer에서 편집하거나 다른 위젯 클래스로 교체할 수 있습니다.
	UPROPERTY(EditDefaultsOnly, Category="Multiplayer|UI")
	TSoftClassPtr<class ULobbyMenuWidget> MultiplayerMenuClass;
	UPROPERTY(Transient)
	TObjectPtr<class ULobbyMenuWidget> MultiplayerMenu;
	UPROPERTY(Transient) TObjectPtr<class UGeneratorRepairWidget> GeneratorRepairUI;
	/** Local lobby roster, separate from the interactive Tab menu. */
	UPROPERTY(Transient) TObjectPtr<class ULobbyHUDWidget> LobbyHUD;
	/** Lobby panel at the top center with the player's own money and bought items. */
	UPROPERTY(Transient) TObjectPtr<class UShopStatusWidget> ShopStatus;
	/** Microphone indicator in the lobby, shown while the player is in a room. */
	UPROPERTY(Transient) TObjectPtr<class UMicrophoneIndicatorWidget> LobbyMicrophone;
	/** Local health, stamina and microphone presentation in gameplay maps. */
	UPROPERTY(Transient) TObjectPtr<class USurvivalHUDWidget> SurvivalHUD;
	bool bMultiplayerMenuOpen = false;
	/** Menu opened with Esc, created the first time it opens. */
	UPROPERTY(Transient) TObjectPtr<class UEscapeMenuWidget> EscapeMenu;
	/** Whether the Esc menu is open. */
	bool bEscapeMenuOpen = false;
	/** Results of the last round, shown once after returning to the lobby. */
	UPROPERTY(Transient) TObjectPtr<class URoundResultsWidget> RoundResults;
	/** Whether the results screen is up. */
	bool bRoundResultsOpen = false;
	/** Shows the mouse, stops the character from moving or turning, and focuses Focus while a menu is open; gives control back otherwise. */
	void ApplyMenuInput(class UUserWidget* Focus);
	/** Pressing Esc: closes the Tab menu if it is open, otherwise toggles the Esc menu. */
	void HandleEscapePressed();
	/** Settings popup opened from the Tab or Esc menu. */
	UPROPERTY(Transient) TObjectPtr<class UGameSettingsWidget> SettingsPopup;
	/** Server: set when the owning player reports that loading finished. */
	bool bLoadingReady = false;
	/** Receives the owning player's loading report. */
	UFUNCTION(Server, Reliable) void ServerReportLoadingReady();

	/** Input mapping context setup */
	virtual void SetupInputComponent() override;

	/** Keeps the player's voice sending in step with the talk mode, the push-to-talk key and the radio. */
	virtual void PlayerTick(float DeltaTime) override;

	/** Hides or shows the HUD widgets, following the HUD option in the settings. */
	void UpdateHUDVisibility();
	/** HUD widgets collapsed by the HUD option, with the visibility each had, to put back when the HUD is turned on. */
	TMap<TWeakObjectPtr<UUserWidget>, ESlateVisibility> HUDHiddenVisibility;
	/** HUD widgets made elsewhere (the inventory blueprint, the character's carry bar and shell count), found by class. */
	TArray<TWeakObjectPtr<UUserWidget>> ExtraHUDWidgets;
	/** Real time of the next search for those widgets. */
	double NextHUDWidgetScan = 0.0;

	/** The server turns voice on for every arriving player. The talk mode in the settings decides instead. */
	virtual void ClientEnableNetworkVoice_Implementation(bool bEnable) override;

	/**
	 *  Sends the player's voice with an open microphone, while the push-to-talk key is held, or while the player
	 *  transmits on a radio. Changes the engine's voice state only when the decision changes, unless forced
	 */
	void UpdateVoiceSending(bool bForce);

	/** Whether the player's voice was last set to be sent. */
	bool bSendingVoice = false;

	/** Drops every key, mouse and menu input while the loading screen is up. */
	virtual void ProcessPlayerInput(const float DeltaTime, const bool bGamePaused) override;

	/** Returns true if the player should use UMG touch controls */
	bool ShouldUseTouchControls() const;
};
