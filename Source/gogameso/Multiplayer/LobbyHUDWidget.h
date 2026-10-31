#pragma once
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "LobbyHUDWidget.generated.h"

/** Read-only lobby overlay; never captures input or owns session state. */
UCLASS()
class GOGAMESO_API ULobbyHUDWidget : public UUserWidget
{
	GENERATED_BODY()
protected:
	/** Builds the unobtrusive roster and movement hints. */
	virtual TSharedRef<SWidget> RebuildWidget() override;
	/** Reads replicated player names, including joins and disconnects. */
	virtual void NativeTick(const FGeometry& Geometry, float DeltaTime) override;
	/** Compact roster at the top left. */
	UPROPERTY(Transient) TObjectPtr<class UTextBlock> Roster;
	/** Individual name rows with the reference's pale green connected dot. */
	UPROPERTY(Transient) TObjectPtr<class UVerticalBox> NamesColumn;
	/** Avoids invalidating layout when the roster is unchanged. */
	FString LastRoster;
};
