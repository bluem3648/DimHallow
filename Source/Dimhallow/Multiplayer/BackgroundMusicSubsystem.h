#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "Subsystems/WorldSubsystem.h"
#include "BackgroundMusicSubsystem.generated.h"

class USoundBase;
class UAudioComponent;

/** Which looping music or ambience each kind of map plays. Project Settings > Game > Background Music */
UCLASS(Config=Game, DefaultConfig, meta = (DisplayName="Background Music"))
class DIMHALLOW_API UBackgroundMusicSettings : public UDeveloperSettings
{
	GENERATED_BODY()
public:
	UBackgroundMusicSettings();

	/** Played on the title screen */
	UPROPERTY(Config, EditAnywhere, Category="Music")
	TSoftObjectPtr<USoundBase> TitleMusic;

	/** Played in the lobby, before and after joining a room */
	UPROPERTY(Config, EditAnywhere, Category="Music")
	TSoftObjectPtr<USoundBase> LobbyMusic;

	/** Played on every game map */
	UPROPERTY(Config, EditAnywhere, Category="Music")
	TSoftObjectPtr<USoundBase> GameAmbience;

	/** Forest sounds that come and go on game maps, one at a time, with quiet in between. A stretch of one picked at random each time */
	UPROPERTY(Config, EditAnywhere, Category="Ambience")
	TArray<TSoftObjectPtr<USoundBase>> OccasionalAmbience;

	/** How long each stretch of forest sound plays, picked at random between the two */
	UPROPERTY(Config, EditAnywhere, Category="Ambience", meta = (Units = "s"))
	FVector2D AmbienceLength = FVector2D(25.0f, 45.0f);

	/** Quiet between two stretches, picked at random between the two */
	UPROPERTY(Config, EditAnywhere, Category="Ambience", meta = (Units = "s"))
	FVector2D AmbienceGap = FVector2D(20.0f, 50.0f);

	/** Time each stretch takes to fade in and out */
	UPROPERTY(Config, EditAnywhere, Category="Ambience", meta = (ClampMin = 0, Units = "s"))
	float AmbienceFadeTime = 4.0f;

	/** Loudness of the forest sounds, before the player's master volume */
	UPROPERTY(Config, EditAnywhere, Category="Ambience", meta = (ClampMin = 0, ClampMax = 2))
	float AmbienceVolume = 0.5f;

	/** Loudness of the music, before the player's master volume */
	UPROPERTY(Config, EditAnywhere, Category="Music", meta = (ClampMin = 0, ClampMax = 2))
	float Volume = 0.5f;

	/** Time the music takes to fade in when a map starts */
	UPROPERTY(Config, EditAnywhere, Category="Music", meta = (ClampMin = 0, Units = "s"))
	float FadeInTime = 2.0f;
};

/** Plays the map's looping background music on each player's own machine while the world runs. */
UCLASS()
class DIMHALLOW_API UBackgroundMusicSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()
public:
	/** Only game worlds with a local screen get music */
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

	/** Starts the music that fits this map */
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;

	/** Stops the music when the world goes away */
	virtual void Deinitialize() override;

private:
	/** Music currently playing in this world */
	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> Music;

	/** Forest sound currently playing in this world, if any */
	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> Ambience;

	/** Next stretch of forest sound */
	FTimerHandle AmbienceTimer;

	/** Starts a random stretch of one of the forest sounds and schedules the next */
	void PlayAmbienceStretch();
};
