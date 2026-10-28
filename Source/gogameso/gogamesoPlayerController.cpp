// Copyright Epic Games, Inc. All Rights Reserved.


#include "gogamesoPlayerController.h"
#include "gogamesoCharacter.h"
#include "EngineUtils.h"
#include "Match/RoundState.h"
#include "Interaction/GeneratorRepairWidget.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "InputMappingContext.h"
#include "gogamesoCameraManager.h"
#include "Blueprint/UserWidget.h"
#include "gogameso.h"
#include "Widgets/Input/SVirtualJoystick.h"
#include "Multiplayer/MultiplayerSessionSubsystem.h"
#include "Multiplayer/LobbyMenuWidget.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Components/InputComponent.h"

AgogamesoPlayerController::AgogamesoPlayerController()
{
	// set the player camera manager class
	PlayerCameraManagerClass = AgogamesoCameraManager::StaticClass();
	MultiplayerMenuClass = TSoftClassPtr<ULobbyMenuWidget>(FSoftObjectPath(TEXT("/Game/UI/Multiplayer/WBP_LobbyMenu.WBP_LobbyMenu_C")));
}

void AgogamesoPlayerController::BeginPlay()
{
	Super::BeginPlay();

	if (IsLocalPlayerController() && GetWorld()->GetGameViewport())
	{
		GeneratorRepairUI = CreateWidget<UGeneratorRepairWidget>(this, UGeneratorRepairWidget::StaticClass());
		if (GeneratorRepairUI) GeneratorRepairUI->AddToPlayerScreen(20);
		auto* Sessions = GetGameInstance()->GetSubsystem<UMultiplayerSessionSubsystem>();
		Sessions->NotifyWorldReady(GetWorld());
		if (UClass* MenuClass = MultiplayerMenuClass.LoadSynchronous())
		{
			MultiplayerMenu = CreateWidget<ULobbyMenuWidget>(this, MenuClass);
			if (MultiplayerMenu)
			{
				MultiplayerMenu->AddToPlayerScreen(100);
				MultiplayerMenu->SetVisibility(ESlateVisibility::Collapsed);
				if (Sessions->IsLobbyWorld()) ToggleMultiplayerMenu();
			}
		}
		else UE_LOG(Loggogameso, Error, TEXT("WBP_LobbyMenu could not be loaded. Check MultiplayerMenuClass."));
	}

	
	// only spawn touch controls on local player controllers
	if (IsLocalPlayerController() && ShouldUseTouchControls())
	{
		// spawn the mobile controls widget
		MobileControlsWidget = CreateWidget<UUserWidget>(this, MobileControlsWidgetClass);

		if (MobileControlsWidget)
		{
			// add the controls to the player screen
			MobileControlsWidget->AddToPlayerScreen(0);

		} else {

			UE_LOG(Loggogameso, Error, TEXT("Could not spawn mobile controls widget."));

		}

	}
}

void AgogamesoPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();
	InputComponent->BindKey(EKeys::RightBracket, IE_Pressed, this, &ThisClass::NextSpectator);
	InputComponent->BindKey(EKeys::Tab, IE_Pressed, this, &ThisClass::ToggleMultiplayerMenu);

	// only add IMCs for local player controllers
	if (IsLocalPlayerController())
	{
		// Add Input Mapping Context
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
		{
			for (UInputMappingContext* CurrentContext : DefaultMappingContexts)
			{
				Subsystem->AddMappingContext(CurrentContext, 0);
			}

			// only add these IMCs if we're not using mobile touch input
			if (!ShouldUseTouchControls())
			{
				for (UInputMappingContext* CurrentContext : MobileExcludedMappingContexts)
				{
					Subsystem->AddMappingContext(CurrentContext, 0);
				}
			}
		}
	}
	
}

bool AgogamesoPlayerController::ShouldUseTouchControls() const
{
	// are we on a mobile platform? Should we force touch?
	return SVirtualJoystick::ShouldDisplayTouchInterface() || bForceTouchControls;
}

void AgogamesoPlayerController::ToggleMultiplayerMenu()
{
	if (!IsLocalPlayerController() || !MultiplayerMenu) return;
	bMultiplayerMenuOpen = !bMultiplayerMenuOpen;
	if (bMultiplayerMenuOpen)
		if (AgogamesoCharacter* PawnCharacter = Cast<AgogamesoCharacter>(GetPawn())) PawnCharacter->CancelRepair();
	MultiplayerMenu->SetVisibility(bMultiplayerMenuOpen ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	bShowMouseCursor = bMultiplayerMenuOpen;
	// UI를 조작하는 동안 뒤에서 캐릭터가 움직이거나 회전하지 않게 합니다.
	SetIgnoreMoveInput(bMultiplayerMenuOpen);
	SetIgnoreLookInput(bMultiplayerMenuOpen);
	if (bMultiplayerMenuOpen)
	{
		FInputModeGameAndUI Mode;
		MultiplayerMenu->RefreshMenu();
		Mode.SetWidgetToFocus(MultiplayerMenu->TakeWidget());
		Mode.SetHideCursorDuringCapture(false);
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		SetInputMode(Mode);
	}
	else SetInputMode(FInputModeGameOnly());
}

void AgogamesoPlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// 레벨 이동 시 이전 월드의 메뉴와 콜백이 남지 않게 제거합니다.
	if (MultiplayerMenu) MultiplayerMenu->RemoveFromParent();
	if (GeneratorRepairUI) GeneratorRepairUI->RemoveFromParent();
	GeneratorRepairUI = nullptr;
	MultiplayerMenu = nullptr;
	Super::EndPlay(EndPlayReason);
}

void AgogamesoPlayerController::PawnLeavingGame()
{
	// 엔진이 접속 종료된 플레이어의 폰을 제거하기 전에 서버 인벤토리를 내려놓습니다.
	// 메뉴를 통한 나가기와 연결 끊김 모두 서버가 종료를 감지하면 이 경로를 사용합니다.
	if (AgogamesoCharacter* LeavingCharacter = Cast<AgogamesoCharacter>(GetPawn()))
	{
		if (!LeavingCharacter->DropInventoryOnDisconnect())
		{
			// 실패한 아이템을 폰과 함께 삭제하지 않습니다. 숨겨진 폰이 배치를 재시도합니다.
			UnPossess();
			return;
		}
	}
	Super::PawnLeavingGame();
}

void AgogamesoPlayerController::PlayerTick(float DeltaSeconds)
{
    Super::PlayerTick(DeltaSeconds);
    if (!IsLocalController()) return;
    const auto* Self = Cast<AgogamesoCharacter>(GetPawn());
    if (!Self) return;
    const bool bWatch = Self->HasEscaped() || Self->IsEliminated();
    if (!bWatch)
    {
        if (GetViewTarget() != GetPawn()) SetViewTarget(GetPawn());
        return;
    }
    const auto* Target = Cast<AgogamesoCharacter>(GetViewTarget());
    if (!IsValid(Target) || Target == Self || !Target->CanPlay()) NextSpectator();
}
void AgogamesoPlayerController::NextSpectator()
{
    const auto* Self = Cast<AgogamesoCharacter>(GetPawn());
    if (!IsLocalController() || !Self || (!Self->HasEscaped() && !Self->IsEliminated())) return;
    TArray<AgogamesoCharacter*> Candidates;
    for (TActorIterator<AgogamesoCharacter> It(GetWorld()); It; ++It)
        if (*It != Self && It->CanPlay() && !It->IsActorBeingDestroyed()) Candidates.Add(*It);
    Candidates.Sort([](const AgogamesoCharacter& A, const AgogamesoCharacter& B) { return A.GetName() < B.GetName(); });
    const int32 Index = Candidates.IndexOfByKey(Cast<AgogamesoCharacter>(GetViewTarget()));
    if (Candidates.Num()) SetViewTarget(Candidates[(Index + 1) % Candidates.Num()]);
    else if (GetPawn()) SetViewTarget(GetPawn());
}
void AgogamesoPlayerController::TestDown()
{
#if !UE_BUILD_SHIPPING
    ServerTestDown();
#endif
}
void AgogamesoPlayerController::ServerTestDown_Implementation()
{
#if !UE_BUILD_SHIPPING
    // 괴물 미통합 상태에서도 테스트 가능한 명시적 개발 옵션. 일반 실행에서는 사용 불가입니다.
    if (FParse::Param(FCommandLine::Get(), TEXT("EnableLifeTest")))
        if (auto* PlayerPawn = Cast<AgogamesoCharacter>(GetPawn())) PlayerPawn->DownPlayer();
#endif
}
