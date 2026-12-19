#include "Multiplayer/TitlePlayerController.h"
#include "Multiplayer/TitleScreenWidget.h"
#include "Multiplayer/GameSettingsWidget.h"
#include "Multiplayer/MultiplayerSessionSubsystem.h"
#include "Multiplayer/LoadingScreenSubsystem.h"
#include "Camera/CameraActor.h"
#include "Shop/RoomBank.h"
#include "Engine/GameInstance.h"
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
	// 방을 나오거나 접속에 실패하면 타이틀로 돌아오므로, 도착했음을 알려 이동 작업을 끝냅니다.
	GetGameInstance()->GetSubsystem<UMultiplayerSessionSubsystem>()->NotifyWorldReady(GetWorld());
	ACameraActor* Camera = nullptr;
	for (TActorIterator<ACameraActor> It(GetWorld()); It; ++It)
	{
		if (!Camera) Camera = *It;
		if (It->ActorHasTag(TitleCameraTag)) { Camera = *It; break; }
	}
	if (Camera) SetViewTarget(Camera);
	UGameSettingsWidget::ApplyStartupScreenSettings();
	TitleWidget = CreateWidget<UTitleScreenWidget>(this, TitleWidgetClass);
	if (TitleWidget) TitleWidget->AddToPlayerScreen(100);
	bShowMouseCursor = true;
	FInputModeUIOnly Mode;
	Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	SetInputMode(Mode);
}

void ATitlePlayerController::TestOpenSettings()
{
#if !UE_BUILD_SHIPPING
	if (TitleWidget) TitleWidget->HandleSettings();
#endif
}

void ATitlePlayerController::EndPlay(const EEndPlayReason::Type Reason)
{
	if (TitleWidget) TitleWidget->RemoveFromParent();
	TitleWidget = nullptr;
	Super::EndPlay(Reason);
}

void ATitlePlayerController::TestHostRoom(int32 SlotIndex, bool bContinue)
{
#if !UE_BUILD_SHIPPING
	URoomSaveSubsystem* Saves = GetGameInstance()->GetSubsystem<URoomSaveSubsystem>();
	UMultiplayerSessionSubsystem* Sessions = GetGameInstance()->GetSubsystem<UMultiplayerSessionSubsystem>();
	if (!Saves || !Sessions) return;
	if (bContinue) { if (!Saves->ContinueRoom(SlotIndex)) return; }
	else Saves->StartNewRoom(SlotIndex);
	Sessions->CreateRoom();
#endif
}
