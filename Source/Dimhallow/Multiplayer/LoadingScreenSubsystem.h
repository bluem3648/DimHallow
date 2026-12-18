#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Containers/Ticker.h"
#include "LoadingScreenSubsystem.generated.h"

class UTexture2D;
class SWidget;
class FLoadingProgress;
struct FWorldContext;

/** What a game map shows on its loading screen. */
USTRUCT()
struct FLoadingScreenMapInfo
{
	GENERATED_BODY()

	/** Map this entry describes. */
	UPROPERTY(EditAnywhere, Category="Loading")
	TSoftObjectPtr<UWorld> Map;

	/** Name shown in large type. */
	UPROPERTY(EditAnywhere, Category="Loading")
	FText DisplayName;

	/** One line under the name. Hidden when empty. */
	UPROPERTY(EditAnywhere, Category="Loading")
	FText Description;

	/** Preview picture. An empty frame is shown while the map has none. */
	UPROPERTY(EditAnywhere, Category="Loading")
	TSoftObjectPtr<UTexture2D> Image;
};

/** Loading screen options, under Project Settings > Game > Loading Screen. */
UCLASS(Config=Game, DefaultConfig, meta=(DisplayName="Loading Screen"))
class DIMHALLOW_API ULoadingScreenSettings : public UDeveloperSettings
{
	GENERATED_BODY()
public:
	/** Adds the current test map so it has a readable name. */
	ULoadingScreenSettings();

	/** Game maps with their name, description and preview picture. They are numbered MAP 01, MAP 02... in this order. */
	UPROPERTY(Config, EditAnywhere, Category="Loading")
	TArray<FLoadingScreenMapInfo> Maps;

	/** Hints shown one at a time above the progress bar, in random order */
	UPROPERTY(Config, EditAnywhere, Category="Loading|Tips")
	TArray<FText> Tips;

	/** How long each hint stays before the next one */
	UPROPERTY(Config, EditAnywhere, Category="Loading|Tips", meta = (ClampMin = 1, Units = "s"))
	float TipInterval = 5.0f;

	/** Shortest time the screen stays up, so quick loads don't flash. */
	UPROPERTY(Config, EditAnywhere, Category="Loading", meta = (ClampMin = 0, Units = "s"))
	float MinimumDisplayTime = 0.8f;

	/** Time the screen takes to fade out once loading is done. */
	UPROPERTY(Config, EditAnywhere, Category="Loading", meta = (ClampMin = 0, Units = "s"))
	float FadeOutTime = 0.35f;

	/** Longest wait for shaders to finish compiling after the map has loaded. */
	UPROPERTY(Config, EditAnywhere, Category="Loading|Ready", meta = (ClampMin = 0, Units = "s"))
	float MaxShaderWait = 30.0f;

	/** Longest wait for textures to finish streaming in after the map has loaded. */
	UPROPERTY(Config, EditAnywhere, Category="Loading|Ready", meta = (ClampMin = 0, Units = "s"))
	float MaxTextureWait = 10.0f;

	/** Longest wait for the navmesh around monsters and players to finish building on the server, so it doesn't drop the frame rate once play starts. */
	UPROPERTY(Config, EditAnywhere, Category="Loading|Ready", meta = (ClampMin = 0, Units = "s"))
	float MaxNavigationWait = 15.0f;

	/** How long the navmesh build must stay idle before it counts as done. Monsters register their build areas over a few frames after spawning. */
	UPROPERTY(Config, EditAnywhere, Category="Loading|Ready", meta = (ClampMin = 0, Units = "s"))
	float NavigationSettleTime = 0.5f;

	/**
	 *  Navmesh tiles built at the same time while the screen covers the game. During play they are built one at a time to keep the frame rate,
	 *  which takes most of a minute for a whole map. 0 keeps building one at a time
	 */
	UPROPERTY(Config, EditAnywhere, Category="Loading|Ready", meta = (ClampMin = 0))
	int32 NavigationJobsWhileLoading = 12;

	/**
	 *  How long every loaded effect plays once in front of the camera, hidden behind the screen, before it is removed.
	 *  This builds what the renderer needs the first time an effect is drawn, so the first shot doesn't stall. 0 turns it off
	 */
	UPROPERTY(Config, EditAnywhere, Category="Loading|Ready", meta = (ClampMin = 0, Units = "s"))
	float EffectRehearsalTime = 0.3f;

	/**
	 *  Longest time spent drawing every module and monster kind of the map once behind the screen.
	 *  The graphics card prepares each of them the first time it is drawn, which otherwise stalls the game when a player first walks up to them. 0 turns it off
	 */
	UPROPERTY(Config, EditAnywhere, Category="Loading|Ready", meta = (ClampMin = 0, Units = "s"))
	float MaxViewRehearsalTime = 6.0f;

	/** Frames each picture is held while drawing the map behind the screen. The first draws the surfaces, the next ones the lighting and details that follow */
	UPROPERTY(Config, EditAnywhere, Category="Loading|Ready", meta = (ClampMin = 1))
	int32 ViewRehearsalFrames = 3;

	/** Longest wait for every player to finish loading the game map. The server also stops waiting after this long. */
	UPROPERTY(Config, EditAnywhere, Category="Loading|Ready", meta = (ClampMin = 0, Units = "s"))
	float MaxPlayerWait = 60.0f;

	/** The screen is removed after this long no matter what, so a stuck request can't hide the game for good. */
	UPROPERTY(Config, EditAnywhere, Category="Loading", meta = (ClampMin = 1, Units = "s"))
	float MaximumDisplayTime = 120.0f;
};

/**
 *  Covers the screen while moving between title, lobby, room and game maps.
 *  Drawn on the game viewport while the game keeps running (session requests, seamless travel)
 *  and handed to the movie player while a map load blocks the game thread
 */
UCLASS()
class DIMHALLOW_API ULoadingScreenSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()
public:
	/** Hooks map loading and travel notifications. */
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	/** Removes the hooks and the screen. */
	virtual void Deinitialize() override;

	/** Shows the plain screen with a short message until the next map finishes loading. */
	void ShowMessage(const FText& Message);
	/** Shows the map card for a map package path until that map finishes loading. */
	void ShowMap(const FString& MapPackage);
	/** Fades the screen out once it has been up for the minimum display time. */
	void Hide();
	/** Whether the screen is up or fading out. */
	bool IsShowing() const { return bActive; }

private:
	/** Hands the screen to the movie player when a blocking map load starts. */
	void HandlePreLoadMap(const FWorldContext& Context, const FString& LoadingMap);
	/** Starts checking whether the destination map is ready to play. */
	void HandlePostLoadMap(UWorld* World);
	/** Seamless travel is started by the host for everyone, so each player shows the screen here. */
	void HandleSeamlessTravelStart(UWorld* World, const FString& TravelMap);
	/** Puts the screen up and speeds up shader compiling while it is up. */
	void BeginShow();
	/** Turns every game sound down while the screen covers a loading map, and back up as it fades. 1 is normal */
	static void SetGameAudioLevel(float Level);
	/**
	 *  Whether the loaded map can be shown: streaming done, own controller, pawn and HUD set up,
	 *  shaders compiled, textures streamed in and, on game maps, every player loaded.
	 *  Shader, texture and player waits each give up after their limit in the settings.
	 *  OutFraction is how much of that is done, 0 to 1, for the progress bar
	 */
	bool IsWorldReady(double Waited, float& OutFraction);
	/**
	 *  Starts compiling every loaded Niagara effect that isn't compiled yet and returns how many are still compiling.
	 *  Editor and editor-launched games otherwise compile an effect the first time it plays, stalling that frame.
	 *  Always 0 in packaged games, whose effects are compiled when cooked.
	 *  Compiled effects also start building their GPU pipelines (PSOs), counted with the shader work
	 */
	int32 WarmUpEffects();
	/** Plays every compiled effect once in front of the camera behind the screen; true once that has run long enough. */
	bool RehearseEffects(UWorld* World, APlayerController* PC);
	/** Looks at every module and monster kind of the map once behind the screen; true once all have been drawn. */
	bool RehearseViews(UWorld* World, APlayerController* PC);

	/** Builds many navmesh tiles at once while the screen hides the frame rate, or goes back to one at a time for play. */
	void SetFastNavigationBuild(UWorld* World, bool bFast);

	/** Removes the effects played behind the screen and gives the camera back. */
	void StopRehearsal();
	/** Waits for the world to be ready, then runs the fade out; also enforces the safety timeout. */
	bool Tick(float DeltaTime);
	/** Builds a new screen widget from the current content. */
	TSharedRef<SWidget> MakeScreen() const;
	/** Puts the screen on top of the game viewport, replacing an earlier copy. */
	void AddToViewport();
	/** Takes the screen off the game viewport. */
	void RemoveFromViewport();
	/** Whether a world belongs to this game instance, since PIE runs several at once. */
	bool IsOwnWorld(const UWorld* World) const;

	/** True from Show until the fade out finishes. */
	bool bActive = false;
	/** True once loading is done and the screen is waiting to fade out. */
	bool bHiding = false;
	/** When the screen was shown. */
	double ShowTime = 0.0;
	/** When loading was reported done. */
	double HideRequestTime = 0.0;
	/** True between the destination map loading and the world being ready. */
	bool bWaitingForWorld = false;
	/** When the destination map finished loading. */
	double WorldLoadedTime = 0.0;
	/** Set once this player has told the server it finished loading. */
	bool bReportedReady = false;
	/** Set once the screen stopped waiting for map generation, so the warning is logged only once. */
	bool bGaveUpOnMapGen = false;
	/** When the progress bar first showed 100%, so the screen fades only after the bar is full. */
	double BarFullTime = 0.0;
	/** Progress shown by the bar, shared with the screens. Replaced each time the screen is shown */
	TSharedPtr<FLoadingProgress> Progress;
	/** Map being loaded in the background by seamless travel, whose load percentage feeds the bar. */
	FString AsyncLoadingMap;
	/** Most shader and texture work seen since the map loaded, so the remaining work can be shown as a fraction. */
	int64 ShaderWorkPeak = 0, TextureWorkPeak = 0, NavigationWorkPeak = 0;
	/** Time since the map loaded at which the navmesh build was last seen idle, or a negative number while it's busy. */
	double NavigationIdleSince = -1.0;
	/** Effects asked to compile on this loading screen, so each is asked only once. */
	TSet<TWeakObjectPtr<class UNiagaraSystem>> EffectsCompiling;
	/** Effects that couldn't start compiling, left to compile when first played. */
	TSet<TWeakObjectPtr<class UNiagaraSystem>> EffectsSkipped;
	/** Effects playing behind the screen. */
	TArray<TWeakObjectPtr<class UNiagaraComponent>> RehearsalEffects;
	/** True while navmesh tiles are built many at a time. */
	bool bFastNavigation = false;

	/** Places still to be looked at behind the screen, last one first. */
	TArray<FTransform> RehearsalViews;

	/** Frames the current place has been shown. */
	int32 RehearsalViewFrames = 0;

	/** When the look around behind the screen started, 0 if not yet on this load. */
	double ViewRehearsalStart = 0.0;

	/** Set once the look around is over, so it runs once for each load. */
	bool bViewsRehearsed = false;

	/** Moves the picture while looking around behind the screen. */
	UPROPERTY(Transient)
	TObjectPtr<class UViewRehearsalCamera> RehearsalCamera;

	/** When the effects started playing behind the screen, 0 if not yet on this load. */
	double RehearsalStart = 0.0;

	/** Line under the spinner or above the progress line. */
	FText Message;
	/** Shows the map card instead of the plain screen. */
	bool bMapCard = false;
	/** MAP 01 style label. */
	FText MapLabel;
	/** Map name on the card. */
	FText MapName;
	/** Map description on the card. */
	FText MapDescription;
	/** Map picture, kept loaded while the screen is up. */
	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> MapImage;

	/** Copy of the screen on the game viewport. */
	TSharedPtr<SWidget> ViewportScreen;
	/** Map loading and travel hooks. */
	FDelegateHandle PreLoadHandle, PostLoadHandle, SeamlessHandle;
	/** Per-frame update for the fade out. */
	FTSTicker::FDelegateHandle TickHandle;
};
