#pragma once
#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "TitlePlayerController.generated.h"

/** Local title-only controller. No player pawn, inventory, gameplay HUD or lobby menu. */
UCLASS()
class DIMHALLOW_API ATitlePlayerController : public APlayerController
{
	GENERATED_BODY()
public:
	/** Uses a placed camera rather than automatically following a pawn. */
	ATitlePlayerController();
	/** Development only: opens the settings popup, for checking the layout. */
	UFUNCTION(Exec) void TestOpenSettings();

	/** Development only: opens a room in a save slot (0 to 2), continuing it when bContinue, as the title's slot buttons do */
	UFUNCTION(Exec) void TestHostRoom(int32 SlotIndex, bool bContinue);
protected:
	/** Selects the title camera, creates the menu and tells the session subsystem the title has loaded. */
	virtual void BeginPlay() override;
	/** Removes the menu before map travel. */
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	/** A camera with this actor tag wins over other cameras in the background map. */
	UPROPERTY(EditDefaultsOnly, Category="Title") FName TitleCameraTag = TEXT("TitleCamera");
	/** Configurable presentation widget for future title design work. */
	UPROPERTY(EditDefaultsOnly, Category="Title") TSubclassOf<class UTitleScreenWidget> TitleWidgetClass;
	/** Active local menu. */
	UPROPERTY(Transient) TObjectPtr<class UTitleScreenWidget> TitleWidget;
};
