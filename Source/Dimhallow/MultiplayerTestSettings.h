#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "MultiplayerTestSettings.generated.h"

/**
 *  Lightweight rendering settings for testing multiplayer on a single machine.
 *  Every Play In Editor player renders its own copy of the world, so video memory use multiplies with the player count.
 *  These settings trade visual quality for memory through console variables only: nothing is saved to the project settings,
 *  and the previous values are put back when they are turned off.
 *  Toggle by hand with the console command Dimhallow.LightweightRendering 0|1
 */
namespace MultiplayerTestSettings
{
	/** Applies or reverts the lightweight rendering settings */
	DIMHALLOW_API void SetLightweightRendering(bool bEnable);

	/** Returns true while the lightweight rendering settings are applied */
	DIMHALLOW_API bool IsLightweightRenderingEnabled();
}

/**
 *  Turns the lightweight rendering settings on by itself when a Play In Editor session has two or more players,
 *  and back off when the session ends. Never exists outside Play In Editor, so single player sessions,
 *  packaged games and the editor viewport are left alone
 */
UCLASS()
class UMultiplayerTestSettingsSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

protected:

	/** Only Play In Editor worlds get this subsystem */
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

public:

	/** Checks how many players the session has */
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;

	/** Reverts the settings if this session turned them on */
	virtual void Deinitialize() override;
};
