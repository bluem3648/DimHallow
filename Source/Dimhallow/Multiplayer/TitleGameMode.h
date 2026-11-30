#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "TitleGameMode.generated.h"

/** Background-only map mode without gameplay actors or a controllable character. */
UCLASS()
class DIMHALLOW_API ATitleGameMode : public AGameModeBase
{
	GENERATED_BODY()
public:
	/** Installs the dedicated title controller and disables player spawning. */
	ATitleGameMode();

protected:
	/**
	 *  Reopens the title without listening if it was opened as a listen server, as the editor's Standalone launch does.
	 *  The listen socket it holds is only freed after the next map has loaded, so the lobby couldn't listen on the same port
	 *  and the first room creation fell back to the title
	 */
	virtual void BeginPlay() override;
};
