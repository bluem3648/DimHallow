#pragma once
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "LobbyHUDWidget.generated.h"

/**
 *  Read-only lobby overlay with the key hints at the bottom left; never captures input or owns session state.
 *  The room title and player count live in the top band (UShopStatusWidget)
 */
UCLASS()
class DIMHALLOW_API ULobbyHUDWidget : public UUserWidget
{
	GENERATED_BODY()
protected:
	/** Builds the movement and menu key hints. */
	virtual TSharedRef<SWidget> RebuildWidget() override;
};
