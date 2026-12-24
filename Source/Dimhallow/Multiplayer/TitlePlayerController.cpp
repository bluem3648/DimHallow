#include "Multiplayer/TitlePlayerController.h"
#include "Multiplayer/TitleScreenWidget.h"
#include "Multiplayer/GameSettingsWidget.h"
#include "Multiplayer/MultiplayerSessionSubsystem.h"
#include "Multiplayer/LoadingScreenSubsystem.h"
#include "Multiplayer/SStudioSplash.h"
#include "Engine/GameViewportClient.h"
#include "Misc/Paths.h"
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
	// 게임을 켜고 타이틀이 처음 열릴 때만 스튜디오 로고를 띄웁니다. 방에서 돌아온 타이틀에서는 띄우지 않습니다.
	static TWeakObjectPtr<UGameInstance> SplashShownFor;
	UGameViewportClient* Viewport = GetWorld()->GetGameViewport();
	if (bShowStudioSplash && Viewport && SplashShownFor.Get() != GetGameInstance())
	{
		SplashShownFor = GetGameInstance();
		Splash = SNew(SStudioSplash)
			.LogoFile(FPaths::ProjectContentDir() / SplashLogoFile)
			.LogoPixelSize(SplashLogoPixelSize)
			.LogoHeight(SplashLogoHeight)
			.FadeIn(SplashFadeIn).Hold(SplashHold).FadeOut(SplashFadeOut).Reveal(SplashReveal)
			.OnFinished(FSimpleDelegate::CreateUObject(this, &ATitlePlayerController::FinishSplash));
		Viewport->AddViewportWidgetContent(Splash.ToSharedRef(), 1000);
		Mode.SetWidgetToFocus(Splash);
	}
	SetInputMode(Mode);
}

void ATitlePlayerController::FinishSplash()
{
	if (Splash)
	{
		if (UGameViewportClient* Viewport = GetWorld() ? GetWorld()->GetGameViewport() : nullptr)
			Viewport->RemoveViewportWidgetContent(Splash.ToSharedRef());
		Splash.Reset();
	}
	if (!TitleWidget) return;
	FInputModeUIOnly Mode;
	Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	SetInputMode(Mode);
	TitleWidget->FocusPrimary();
}

void ATitlePlayerController::TestOpenSettings()
{
#if !UE_BUILD_SHIPPING
	if (TitleWidget) TitleWidget->HandleSettings();
#endif
}

void ATitlePlayerController::EndPlay(const EEndPlayReason::Type Reason)
{
	if (Splash)
	{
		if (UGameViewportClient* Viewport = GetWorld() ? GetWorld()->GetGameViewport() : nullptr)
			Viewport->RemoveViewportWidgetContent(Splash.ToSharedRef());
		Splash.Reset();
	}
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
