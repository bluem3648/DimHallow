#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "TitleGameMode.generated.h"

/** Background-only map mode without gameplay actors or a controllable character. */
UCLASS()
class GOGAMESO_API ATitleGameMode : public AGameModeBase
{
	GENERATED_BODY()
public:
	/** Installs the dedicated title controller and disables player spawning. */
	ATitleGameMode();
};
