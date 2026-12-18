#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Containers/Ticker.h"
#include "TestScriptSubsystem.generated.h"

/**
 *  Development only: runs console commands given on the command line, one after another across map changes,
 *  so a packaged or standalone game can be tested without typing. -DimTestScript="cmd; wait 5; waitmap Lv_Lobby; cmd"
 *  "wait N" pauses N seconds, "waitmap Name" waits until a level whose name contains Name is loaded with a player,
 *  "quit" closes the game. Anything else is sent to the first local player's console
 */
UCLASS()
class DIMHALLOW_API UTestScriptSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:

	/** Reads the script from the command line */
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	/** Stops running the script */
	virtual void Deinitialize() override;

protected:

	/** Commands still to run */
	TArray<FString> Steps;

	/** Clock time (FPlatformTime::Seconds) when the next command runs */
	double WaitUntil = 0.0;

	/** Level name being waited for, empty when not waiting for one */
	FString WaitMap;

	/** Runs the script */
	FTSTicker::FDelegateHandle TickHandle;

	/** Runs as many commands as are due */
	bool Tick(float DeltaTime);
};
