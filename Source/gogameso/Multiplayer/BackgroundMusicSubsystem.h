#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "Subsystems/WorldSubsystem.h"
#include "BackgroundMusicSubsystem.generated.h"

class USoundBase;
class UAudioComponent;

/** Which looping music or ambience each kind of map plays. Project Settings > Game > Background Music */
UCLASS(Config=Game, DefaultConfig, meta = (DisplayName="Background Music"))
class GOGAMESO_API UBackgroundMusicSettings : public UDeveloperSettings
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

	/** Loudness of the music, before the player's master volume */
	UPROPERTY(Config, EditAnywhere, Category="Music", meta = (ClampMin = 0, ClampMax = 2))
	float Volume = 0.5f;

	/** Time the music takes to fade in when a map starts */
	UPROPERTY(Config, EditAnywhere, Category="Music", meta = (ClampMin = 0, Units = "s"))
	float FadeInTime = 2.0f;
};

/** Plays the map's looping background music on each player's own machine while the world runs. */
UCLASS()
class GOGAMESO_API UBackgroundMusicSubsystem : public UWorldSubsystem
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
};
