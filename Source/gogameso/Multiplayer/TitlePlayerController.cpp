#include "Multiplayer/TitlePlayerController.h"
#include "Multiplayer/TitleScreenWidget.h"
#include "Multiplayer/MultiplayerSessionSubsystem.h"
#include "Camera/CameraActor.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/PackageName.h"

ATitlePlayerController::ATitlePlayerController()
{
	bAutoManageActiveCameraTarget = false;
	TitleWidgetClass = UTitleScreenWidget::StaticClass();
}

void ATitlePlayerController::BeginPlay()
{
	Super::BeginPlay();
	if (!IsLocalController()) return;
	ACameraActor* Camera = nullptr;
	for (TActorIterator<ACameraActor> It(GetWorld()); It; ++It)
	{
		if (!Camera) Camera = *It;
		if (It->ActorHasTag(TitleCameraTag)) { Camera = *It; break; }
	}
	if (Camera) SetViewTarget(Camera);
	UTitleScreenWidget::ApplyStartupScreenSettings();
	TitleWidget = CreateWidget<UTitleScreenWidget>(this, TitleWidgetClass);
	if (TitleWidget) TitleWidget->AddToPlayerScreen(100);
	bShowMouseCursor = true;
	FInputModeUIOnly Mode;
	Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	SetInputMode(Mode);
}

void ATitlePlayerController::OpenLobby()
{
	if (!IsLocalController() || bOpeningLobby || !FPackageName::DoesPackageExist(UMultiplayerSessionSubsystem::LobbyMap)) return;
	bOpeningLobby = true;
	UGameplayStatics::OpenLevel(this, FName(UMultiplayerSessionSubsystem::LobbyMap));
}

void ATitlePlayerController::EndPlay(const EEndPlayReason::Type Reason)
{
	if (TitleWidget) TitleWidget->RemoveFromParent();
	TitleWidget = nullptr;
	Super::EndPlay(Reason);
}
