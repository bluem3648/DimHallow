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

	/** Shows the studio logo over the title the first time the title opens after the game starts. */
	UPROPERTY(EditDefaultsOnly, Category="Title|Splash") bool bShowStudioSplash = true;
	/** Logo image with a transparent background, relative to the Content folder. Staged as a loose file, not cooked */
	UPROPERTY(EditDefaultsOnly, Category="Title|Splash") FString SplashLogoFile = TEXT("UI/Splash/GOSA_Logo.png");
	/** Pixel size of the logo image, for its aspect ratio. */
	UPROPERTY(EditDefaultsOnly, Category="Title|Splash") FVector2D SplashLogoPixelSize = FVector2D(1600, 1520);
	/** Height of the logo on a 1080p screen. */
	UPROPERTY(EditDefaultsOnly, Category="Title|Splash", meta = (ClampMin = 1)) float SplashLogoHeight = 560.0f;
	/** Seconds the logo takes to appear. */
	UPROPERTY(EditDefaultsOnly, Category="Title|Splash", meta = (ClampMin = 0, Units = "s")) float SplashFadeIn = 1.2f;
	/** Seconds the logo stays fully visible. */
	UPROPERTY(EditDefaultsOnly, Category="Title|Splash", meta = (ClampMin = 0, Units = "s")) float SplashHold = 2.0f;
	/** Seconds the logo takes to disappear. */
	UPROPERTY(EditDefaultsOnly, Category="Title|Splash", meta = (ClampMin = 0, Units = "s")) float SplashFadeOut = 1.0f;
	/** Seconds the black background takes to fade away and show the title. */
	UPROPERTY(EditDefaultsOnly, Category="Title|Splash", meta = (ClampMin = 0, Units = "s")) float SplashReveal = 0.8f;
private:
	/** Removes the splash and gives keyboard focus to the title menu. */
	void FinishSplash();
	/** Studio logo on screen, while it is showing. */
	TSharedPtr<class SStudioSplash> Splash;
};
