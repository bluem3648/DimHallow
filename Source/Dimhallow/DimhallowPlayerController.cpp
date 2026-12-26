// Copyright Epic Games, Inc. All Rights Reserved.


#include "DimhallowPlayerController.h"
#include "Voice/VoiceMimicRecorder.h"
#include "Match/SubMission.h"
#include "Match/RoundState.h"
#include "Interaction/CorpseLiftActor.h"
#include "Multiplayer/LobbyMapMonitor.h"
#include "Multiplayer/LobbyNameTagsWidget.h"
#include "NavigationSystem.h"
#include "LandscapeHeightfieldCollisionComponent.h"
#include "DimhallowCharacter.h"
#include "Inventory/InventoryComponent.h"
#include "Shop/ShopRules.h"
#include "Items/KeycardItem.h"
#include "Voice/VoiceChatComponent.h"
#include "FearComponent.h"
#include "Items/ItemBase.h"
#include "Shop/RoomBank.h"
#include "MapGen/GroundCutSubsystem.h"
#include "Interaction/VendingMachineActor.h"
#include "Items/RadioItem.h"
#include "Multiplayer/PlayerOptions.h"
#include "EngineUtils.h"
#include "Encounter/EncounterDirector.h"
#include "Match/RoundState.h"
#include "Interaction/GeneratorRepairWidget.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "InputMappingContext.h"
#include "DimhallowCameraManager.h"
#include "Blueprint/UserWidget.h"
#include "Dimhallow.h"
#include "Widgets/Input/SVirtualJoystick.h"
#include "Multiplayer/MultiplayerSessionSubsystem.h"
#include "Multiplayer/LobbyMenuWidget.h"
#include "Multiplayer/LobbyHUDWidget.h"
#include "Shop/ShopStatusWidget.h"
#include "Interaction/SurvivalHUDWidget.h"
#include "Interaction/CommissionTerminal.h"
#include "Inventory/InventoryWidget.h"
#include "Inventory/ShellDropWidget.h"
#include "Variant_Horror/UI/CarriedBarWidget.h"
#include "Voice/MicrophoneIndicatorWidget.h"
#include "Multiplayer/LoadingScreenSubsystem.h"
#include "Engine/LevelStreaming.h"
#include "TimerManager.h"
#include "Multiplayer/GameSettingsWidget.h"
#include "Multiplayer/EscapeMenuWidget.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Components/InputComponent.h"
#include "GameFramework/PlayerState.h"
#include "DimhallowPlayerState.h"
#include "Interaction/GeneratorActor.h"
#include "Items/BatteryItem.h"
#include "Map/FieldMapWidget.h"
#include "MapGen/MapGenDirector.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "Interaction/ExitGateActor.h"
#include "Monster/MonsterBase.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/DamageType.h"
#include "Monster/FaceClingerMonster.h"
#include "UObject/UObjectIterator.h"
#include "Match/RoundResultsWidget.h"
#include "MapGen/MapGenDirector.h"
#include "MapGen/MapGenAnchorSlot.h"
#include "Interaction/WellWinchActor.h"
#include "Monster/WellHauntActor.h"

ADimhallowPlayerController::ADimhallowPlayerController()
{
	// set the player camera manager class
	PlayerCameraManagerClass = ADimhallowCameraManager::StaticClass();
	MultiplayerMenuClass = TSoftClassPtr<ULobbyMenuWidget>(FSoftObjectPath(TEXT("/Game/UI/Multiplayer/WBP_LobbyMenu.WBP_LobbyMenu_C")));
}

void ADimhallowPlayerController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);
	if (IsLocalController())
	{
		UpdateVoiceSending(false);
		UpdateHUDVisibility();
	}
}

void ADimhallowPlayerController::UpdateHUDVisibility()
{
	const bool bShow = UPlayerOptions::Get()->bShowHUD;
	if (bShow)
	{
		// 숨기기 전의 표시 상태로 되돌립니다. 블루프린트가 스스로 숨겨 둔 위젯은 그대로 숨겨진 채 남습니다.
		for (const TPair<TWeakObjectPtr<UUserWidget>, ESlateVisibility>& Hidden : HUDHiddenVisibility)
			if (UUserWidget* Widget = Hidden.Key.Get()) Widget->SetVisibility(Hidden.Value);
		HUDHiddenVisibility.Reset();
		return;
	}

	// 인벤토리(WBP_Inventory)는 블루프린트 컨트롤러가, 들고 가는 막대와 탄피 표시는 캐릭터가 만들므로 1초마다 종류로 찾아 둡니다.
	const double Now = GetWorld()->GetRealTimeSeconds();
	if (Now >= NextHUDWidgetScan)
	{
		NextHUDWidgetScan = Now + 1.0;
		ExtraHUDWidgets.Reset();
		for (TObjectIterator<UUserWidget> It; It; ++It)
			if (It->GetOwningPlayer() == this && (It->IsA<UInventoryWidget>() || It->IsA<UCarriedBarWidget>() || It->IsA<UShellDropWidget>()))
				ExtraHUDWidgets.Add(*It);
	}

	// 투명도로 숨기면 둥근 테두리 선이 남으므로 아예 접어 둡니다. 메뉴·결산·설정 창과 화면 효과는 늘 보입니다.
	TArray<UUserWidget*, TInlineAllocator<12>> Widgets = { GeneratorRepairUI.Get(), LobbyHUD.Get(), ShopStatus.Get(), LobbyMicrophone.Get(), SurvivalHUD.Get() };
	for (const TWeakObjectPtr<UUserWidget>& Extra : ExtraHUDWidgets) Widgets.Add(Extra.Get());
	for (UUserWidget* Widget : Widgets)
	{
		if (!Widget || Widget->GetVisibility() == ESlateVisibility::Collapsed) continue;
		// 위젯이 숨긴 사이 스스로 다시 보이게 했으면 그 상태를 되돌릴 값으로 기억합니다.
		HUDHiddenVisibility.Add(Widget, Widget->GetVisibility());
		Widget->SetVisibility(ESlateVisibility::Collapsed);
	}
}

void ADimhallowPlayerController::ClientEnableNetworkVoice_Implementation(bool bEnable)
{
	// 서버는 접속·맵 이동 때마다 열린 마이크 기준으로 음성을 켭니다. 설정의 말하기 방식을 다시 적용합니다.
	UpdateVoiceSending(true);
}

void ADimhallowPlayerController::UpdateVoiceSending(bool bForce)
{
	const UPlayerOptions* Options = UPlayerOptions::Get();
	const bool bKeyHeld = Options->bPushToTalk && Options->PushToTalkKey.IsValid() && IsInputKeyDown(Options->PushToTalkKey);
	// 무전기로 송신 중이면 말하기 방식과 관계없이 음성을 보냅니다.
	const bool bRadio = ARadioItem::IsPawnTransmitting(GetPawn());
	const bool bSend = !Options->bPushToTalk || bKeyHeld || bRadio;
	if (!bForce && bSend == bSendingVoice) return;
	bSendingVoice = bSend;
	ToggleSpeaking(bSend);
}

void ADimhallowPlayerController::BeginPlay()
{
	Super::BeginPlay();

	if (IsLocalPlayerController() && GetWorld()->GetGameViewport())
	{
		GeneratorRepairUI = CreateWidget<UGeneratorRepairWidget>(this, UGeneratorRepairWidget::StaticClass());
		if (GeneratorRepairUI) GeneratorRepairUI->AddToPlayerScreen(20);
		auto* Sessions = GetGameInstance()->GetSubsystem<UMultiplayerSessionSubsystem>();
		Sessions->NotifyWorldReady(GetWorld());
		if (Sessions->IsLobbyWorld())
		{
			LobbyHUD = CreateWidget<ULobbyHUDWidget>(this, ULobbyHUDWidget::StaticClass());
			if (LobbyHUD) LobbyHUD->AddToPlayerScreen(10);
			// 로비에서만 다른 플레이어 머리 위에 이름을 띄웁니다. 게임 맵에서는 띄우지 않습니다.
			if (auto* NameTags = CreateWidget<ULobbyNameTagsWidget>(this, ULobbyNameTagsWidget::StaticClass())) NameTags->AddToPlayerScreen(5);
			// 화면 위쪽 띠에 방 이름·팀원 수·내 돈·구매 요약을 보여 줍니다. TAB 메뉴는 같은 자리에서 아래로 펼쳐집니다.
			ShopStatus = CreateWidget<UShopStatusWidget>(this, UShopStatusWidget::StaticClass());
			if (ShopStatus) ShopStatus->AddToPlayerScreen(10);
			// 게임 맵과 같은 자리(화면 가운데 아래)에 마이크 표시를 둡니다. 방에 들어가 있을 때만 보입니다.
			LobbyMicrophone = CreateWidget<UMicrophoneIndicatorWidget>(this, UMicrophoneIndicatorWidget::StaticClass());
			if (LobbyMicrophone)
			{
				LobbyMicrophone->bOnlyInRoom = true;
				LobbyMicrophone->AddToPlayerScreen(10);
				LobbyMicrophone->SetAnchorsInViewport(FAnchors(0.5f, 1.f));
				LobbyMicrophone->SetAlignmentInViewport(FVector2D(0.5f, 1.f));
				LobbyMicrophone->SetPositionInViewport(FVector2D(0, -196), false);
				LobbyMicrophone->SetDesiredSizeInViewport(LobbyMicrophone->IconSize);
			}
		}
		else
		{
			// 체력·지구력과 마이크 표시는 게임 맵에서만 보입니다.
			SurvivalHUD = CreateWidget<USurvivalHUDWidget>(this, USurvivalHUDWidget::StaticClass());
			if (SurvivalHUD) SurvivalHUD->AddToPlayerScreen(10);
		}
		if (UClass* MenuClass = MultiplayerMenuClass.LoadSynchronous())
		{
			MultiplayerMenu = CreateWidget<ULobbyMenuWidget>(this, MenuClass);
			if (MultiplayerMenu)
			{
				MultiplayerMenu->AddToPlayerScreen(100);
				MultiplayerMenu->SetVisibility(ESlateVisibility::Collapsed);
			}
		}
		else UE_LOG(LogDimhallow, Error, TEXT("WBP_LobbyMenu could not be loaded. Check MultiplayerMenuClass."));

		// 뷰포트의 마우스 설정은 맵 이동 후에도 남습니다. 로비 메뉴가 열린 채 이동했어도
		// 게임 맵에서는 메뉴가 닫힌 상태로 시작하므로 입력 모드도 게임 전용으로 되돌립니다.
		if (!bMultiplayerMenuOpen)
		{
			bShowMouseCursor = false;
			SetInputMode(FInputModeGameOnly());
		}
		// 방금 끝난 판의 결산을 받아 두었으면 로비에 도착한 뒤 한 번 보여 줍니다.
		FRoundSummary Summary;
		auto* Results = GetGameInstance()->GetSubsystem<URoundSummarySubsystem>();
		if (Sessions->IsLobbyWorld() && Results && Results->TakePending(Summary)) ShowRoundResults(Summary);
		// 맵 이동 없이 에디터에서 바로 띄운 맵(시험 레벨 PIE)은 로딩 화면이 없어 준비 완료를 알릴 곳이 없습니다.
		// 그대로 두면 서버가 MaxPlayerWait(60초)를 다 기다린 뒤에야 판을 시작해 의뢰가 그동안 비어 있으므로,
		// 레벨 인스턴스(모듈)가 다 불려 오기를 기다렸다가 알립니다. 의뢰는 맵에 목적지가 있는지 보고 고르기 때문입니다
		const auto* Loading = GetGameInstance()->GetSubsystem<ULoadingScreenSubsystem>();
		if (!Loading || !Loading->IsShowing())
		{
			TSharedRef<FTimerHandle> Poll = MakeShared<FTimerHandle>();
			GetWorldTimerManager().SetTimer(*Poll, FTimerDelegate::CreateWeakLambda(this, [this, Poll]()
			{
				const UWorld* World = GetWorld();
				if (World->IsVisibilityRequestPending() || !World->AreAlwaysLoadedLevelsLoaded()) return;
				for (const ULevelStreaming* Streaming : World->GetStreamingLevels())
					if (Streaming && Streaming->ShouldBeLoaded() && !Streaming->IsLevelVisible()) return;
				GetWorldTimerManager().ClearTimer(*Poll);
				ReportLoadingReady();
			}), 0.1f, true);
		}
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

			UE_LOG(LogDimhallow, Error, TEXT("Could not spawn mobile controls widget."));

		}

	}
}

void ADimhallowPlayerController::ToggleFieldMap()
{
	if (!IsLocalController()) return;
	if (FieldMap && FieldMap->IsInViewport())
	{
		CloseFieldMap();
		return;
	}
	// 지도는 생성 맵에서만 펼칩니다. 로비나 시험 맵에는 그릴 것이 없습니다
	if (!AMapGenDirector::Find(GetWorld())) return;
	if (!FieldMap) FieldMap = CreateWidget<UFieldMapWidget>(this, UFieldMapWidget::StaticClass());
	if (!FieldMap) return;
	// 화면 입력은 막지 않아서 보는 동안에도 천천히 걸을 수 있습니다
	FieldMap->SetVisibility(ESlateVisibility::HitTestInvisible);
	FieldMap->AddToPlayerScreen(40);
	if (USoundBase* Unfold = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/Items/Map_Open.Map_Open"))) UGameplayStatics::PlaySound2D(this, Unfold);
	if (ADimhallowCharacter* Reader = Cast<ADimhallowCharacter>(GetPawn())) Reader->SetReadingMap(true);
}

void ADimhallowPlayerController::CloseFieldMap()
{
	if (FieldMap) FieldMap->RemoveFromParent();
	if (ADimhallowCharacter* Reader = Cast<ADimhallowCharacter>(GetPawn())) Reader->SetReadingMap(false);
}

void ADimhallowPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();
	InputComponent->BindKey(EKeys::Tab, IE_Pressed, this, &ThisClass::ToggleMultiplayerMenu);
	InputComponent->BindKey(EKeys::Escape, IE_Pressed, this, &ThisClass::HandleEscapePressed);
	InputComponent->BindKey(EKeys::M, IE_Pressed, this, &ThisClass::ToggleFieldMap);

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

void ADimhallowPlayerController::OpenSettings()
{
	if (!IsLocalPlayerController() || !(bMultiplayerMenuOpen || bEscapeMenuOpen)) return;
	if (!SettingsPopup)
	{
		SettingsPopup = CreateWidget<UGameSettingsWidget>(this, UGameSettingsWidget::StaticClass());
		if (!SettingsPopup) return;
		SettingsPopup->bPopup = true;
		SettingsPopup->OnCloseRequested.AddUObject(this, &ThisClass::CloseSettings);
	}
	if (!SettingsPopup->IsInViewport()) SettingsPopup->AddToPlayerScreen(110);
	SettingsPopup->RefreshSettings();
	FInputModeGameAndUI Mode;
	Mode.SetWidgetToFocus(SettingsPopup->TakeWidget());
	Mode.SetHideCursorDuringCapture(false);
	Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	SetInputMode(Mode);
}

void ADimhallowPlayerController::CloseSettings()
{
	if (!SettingsPopup || !SettingsPopup->IsInViewport()) return;
	SettingsPopup->RemoveFromParent();
	UUserWidget* Menu = bMultiplayerMenuOpen ? static_cast<UUserWidget*>(MultiplayerMenu) : bEscapeMenuOpen ? static_cast<UUserWidget*>(EscapeMenu) : nullptr;
	if (Menu)
	{
		FInputModeGameAndUI Mode;
		Mode.SetWidgetToFocus(Menu->TakeWidget());
		Mode.SetHideCursorDuringCapture(false);
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		SetInputMode(Mode);
	}
}

void ADimhallowPlayerController::ClientReceiveRoundSummary_Implementation(const FRoundSummary& Summary)
{
	if (auto* Results = GetGameInstance() ? GetGameInstance()->GetSubsystem<URoundSummarySubsystem>() : nullptr) Results->SetPending(Summary);
	UE_LOG(LogTemp, Log, TEXT("[Round] Received summary: victory=%d players=%d earned=%d"), Summary.bVictory ? 1 : 0, Summary.Players.Num(), Summary.SaleReward);
}

void ADimhallowPlayerController::ShowRoundResults(const FRoundSummary& Summary)
{
	if (!IsLocalPlayerController()) return;
	if (bMultiplayerMenuOpen) ToggleMultiplayerMenu();
	if (bEscapeMenuOpen) ToggleEscapeMenu();
	if (!RoundResults)
	{
		RoundResults = CreateWidget<URoundResultsWidget>(this, URoundResultsWidget::StaticClass());
		if (!RoundResults) return;
		// Tab 메뉴(100)와 Esc 메뉴(105) 위에 둡니다.
		RoundResults->AddToPlayerScreen(107);
	}
	RoundResults->SetSummary(Summary);
	RoundResults->SetVisibility(ESlateVisibility::Visible);
	if (!bRoundResultsOpen) ApplyMenuInput(RoundResults);
	bRoundResultsOpen = true;
	UE_LOG(LogTemp, Log, TEXT("[Round] Showing results: victory=%d players=%d"), Summary.bVictory ? 1 : 0, Summary.Players.Num());
}

void ADimhallowPlayerController::CloseRoundResults()
{
	if (!bRoundResultsOpen) return;
	bRoundResultsOpen = false;
	if (RoundResults) RoundResults->SetVisibility(ESlateVisibility::Collapsed);
	ApplyMenuInput(nullptr);
}

void ADimhallowPlayerController::TestShowResults(bool bVictory)
{
	FRoundSummary Summary;
	Summary.bVictory = bVictory;
	const TCHAR* Names[] = { TEXT("나"), TEXT("동료 하나"), TEXT("동료 둘"), TEXT("동료 셋") };
	for (int32 i = 0; i < 4; ++i)
	{
		FRoundSummaryPlayer& Row = Summary.Players.AddDefaulted_GetRef();
		Row.Name = Names[i];
		Row.bEscaped = bVictory && i != 2;
		Row.bSelf = i == 0;
	}
	Summary.DurationSeconds = 754;
	Summary.GeneratorsPowered = bVictory ? 3 : 1;
	Summary.GeneratorsTotal = 3;
	Summary.ItemsSold = 4;
	Summary.SoldValue = 260;
	Summary.SaleReward = 260;
	Summary.RoomMoney = 2140;
	ShowRoundResults(Summary);
}

void ADimhallowPlayerController::HandleEscapePressed()
{
	if (bRoundResultsOpen) { CloseRoundResults(); return; }
	// Tab 메뉴가 열려 있으면 Esc는 그 메뉴를 닫기만 합니다. 설정 창은 Esc를 스스로 받아 닫습니다.
	if (bMultiplayerMenuOpen) { ToggleMultiplayerMenu(); return; }
	ToggleEscapeMenu();
}

void ADimhallowPlayerController::ToggleEscapeMenu()
{
	if (!IsLocalPlayerController()) return;
	if (!EscapeMenu)
	{
		EscapeMenu = CreateWidget<UEscapeMenuWidget>(this, UEscapeMenuWidget::StaticClass());
		if (!EscapeMenu) return;
		// Tab 메뉴(100) 위, 설정 창(110) 아래에 둡니다.
		EscapeMenu->AddToPlayerScreen(105);
		EscapeMenu->SetVisibility(ESlateVisibility::Collapsed);
	}
	bEscapeMenuOpen = !bEscapeMenuOpen;
	if (!bEscapeMenuOpen) CloseSettings();
	else if (ADimhallowCharacter* PawnCharacter = Cast<ADimhallowCharacter>(GetPawn())) PawnCharacter->CancelRepair();
	EscapeMenu->SetVisibility(bEscapeMenuOpen ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	if (bEscapeMenuOpen) EscapeMenu->RefreshMenu();
	ApplyMenuInput(bEscapeMenuOpen ? EscapeMenu.Get() : nullptr);
	// 서버도 메뉴가 열린 동안 수리·아이템 사용을 멈춥니다. 여러 플레이어가 하는 게임이라 시간은 멈추지 않습니다.
	ServerSetMenuOpen(bMultiplayerMenuOpen || bEscapeMenuOpen);
}

void ADimhallowPlayerController::ApplyMenuInput(UUserWidget* Focus)
{
	bShowMouseCursor = Focus != nullptr;
	// UI를 조작하는 동안 뒤에서 캐릭터가 움직이거나 회전하지 않게 합니다. 엔진이 횟수로 세므로 열고 닫을 때 한 번씩만 부릅니다.
	SetIgnoreMoveInput(Focus != nullptr);
	SetIgnoreLookInput(Focus != nullptr);
	if (!Focus)
	{
		SetInputMode(FInputModeGameOnly());
		return;
	}
	FInputModeGameAndUI Mode;
	Mode.SetWidgetToFocus(Focus->TakeWidget());
	Mode.SetHideCursorDuringCapture(false);
	Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	SetInputMode(Mode);
}

void ADimhallowPlayerController::ProcessPlayerInput(const float DeltaTime, const bool bGamePaused)
{
	// 로딩 화면이 떠 있는 동안에는 이동·시점·아이템·메뉴 입력을 모두 버립니다.
	// 눌린 키도 비워서 로딩이 끝나는 순간 미리 누른 입력이 실행되지 않게 합니다.
	const ULoadingScreenSubsystem* Loading = GetGameInstance() ? GetGameInstance()->GetSubsystem<ULoadingScreenSubsystem>() : nullptr;
	if (Loading && Loading->IsShowing())
	{
		FlushPressedKeys();
		return;
	}
	Super::ProcessPlayerInput(DeltaTime, bGamePaused);
}

bool ADimhallowPlayerController::ShouldUseTouchControls() const
{
	// are we on a mobile platform? Should we force touch?
	return SVirtualJoystick::ShouldDisplayTouchInterface() || bForceTouchControls;
}

void ADimhallowPlayerController::ToggleMultiplayerMenu()
{
	if (!IsLocalPlayerController() || !MultiplayerMenu) return;
	// 결산 화면이 떠 있으면 Tab은 그 화면을 닫기만 합니다.
	if (bRoundResultsOpen) { CloseRoundResults(); return; }
	// Esc 메뉴가 열려 있으면 Tab은 그 메뉴를 닫기만 합니다.
	if (bEscapeMenuOpen) { ToggleEscapeMenu(); return; }
	bMultiplayerMenuOpen = !bMultiplayerMenuOpen;
	if (!bMultiplayerMenuOpen) CloseSettings();
	if (bMultiplayerMenuOpen)
		if (ADimhallowCharacter* PawnCharacter = Cast<ADimhallowCharacter>(GetPawn())) PawnCharacter->CancelRepair();
	MultiplayerMenu->SetVisibility(bMultiplayerMenuOpen ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	// 펼쳐진 메뉴 판이 위쪽 띠 자리를 덮으므로, 열려 있는 동안 띠는 숨깁니다.
	if (ShopStatus) ShopStatus->SetVisibility(bMultiplayerMenuOpen ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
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
	ServerSetMenuOpen(bMultiplayerMenuOpen);
}

void ADimhallowPlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// 레벨 이동 시 이전 월드의 메뉴와 콜백이 남지 않게 제거합니다.
	if (MultiplayerMenu) MultiplayerMenu->RemoveFromParent();
	if (EscapeMenu) EscapeMenu->RemoveFromParent();
	EscapeMenu = nullptr;
	bEscapeMenuOpen = false;
	if (SettingsPopup) SettingsPopup->RemoveFromParent();
	SettingsPopup = nullptr;
	if (GeneratorRepairUI) GeneratorRepairUI->RemoveFromParent();
	if (LobbyHUD) LobbyHUD->RemoveFromParent();
	LobbyHUD = nullptr;
	if (LobbyMicrophone) LobbyMicrophone->RemoveFromParent();
	LobbyMicrophone = nullptr;
	if (SurvivalHUD) SurvivalHUD->RemoveFromParent();
	SurvivalHUD = nullptr;
	GeneratorRepairUI = nullptr;
	MultiplayerMenu = nullptr;
	Super::EndPlay(EndPlayReason);
}

void ADimhallowPlayerController::PawnLeavingGame()
{
	// 엔진이 접속 종료된 플레이어의 폰을 제거하기 전에 서버 인벤토리를 내려놓습니다.
	// 메뉴를 통한 나가기와 연결 끊김 모두 서버가 종료를 감지하면 이 경로를 사용합니다.
	if (ADimhallowCharacter* LeavingCharacter = Cast<ADimhallowCharacter>(GetPawn()))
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

void ADimhallowPlayerController::TestDown()
{
#if !UE_BUILD_SHIPPING
    ServerTestDown();
#endif
}
void ADimhallowPlayerController::TestGiveItem(const FString& ItemName)
{
#if !UE_BUILD_SHIPPING
	ServerTestGiveItem(ItemName);
#endif
}

void ADimhallowPlayerController::ServerTestGiveItem_Implementation(const FString& ItemName)
{
#if !UE_BUILD_SHIPPING
	auto* PlayerPawn = Cast<ADimhallowCharacter>(GetPawn());
	UInventoryComponent* Inventory = PlayerPawn ? PlayerPawn->GetInventory() : nullptr;
	const FString Path = FString::Printf(TEXT("/Game/Items/BP_Item_%s.BP_Item_%s_C"), *ItemName, *ItemName);
	UClass* ItemClass = LoadClass<AItemBase>(nullptr, *Path, nullptr, LOAD_Quiet | LOAD_NoWarn);
	// 블루프린트 없이 코드로만 있는 아이템(예: BatteryItem)도 줄 수 있게 합니다.
	if (!ItemClass) ItemClass = LoadClass<AItemBase>(nullptr, *FString::Printf(TEXT("/Script/Dimhallow.%sItem"), *ItemName), nullptr, LOAD_Quiet | LOAD_NoWarn);
	if (!Inventory || !ItemClass)
	{
		UE_LOG(LogDimhallow, Warning, TEXT("[Test] TestGiveItem: %s not found"), *Path);
		return;
	}
	// 빈 칸에 넣고 그 칸을 골라 손에 듭니다.
	FActorSpawnParameters Spawn;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AItemBase* Item = GetWorld()->SpawnActor<AItemBase>(ItemClass, PlayerPawn->GetActorTransform(), Spawn);
	const int32 SlotIndex = Inventory->TryAddItem(Item);
	if (SlotIndex == INDEX_NONE)
	{
		UE_LOG(LogDimhallow, Warning, TEXT("[Test] TestGiveItem: inventory is full"));
		Item->Destroy();
		return;
	}
	Inventory->RequestSelectSlot(SlotIndex);
#endif
}

void ADimhallowPlayerController::TestThirdPerson(float Distance, float Yaw)
{
#if !UE_BUILD_SHIPPING
	if (auto* PlayerPawn = Cast<ADimhallowCharacter>(GetPawn())) PlayerPawn->ToggleDebugOrbitCamera(Distance, Yaw);
#endif
}

void ADimhallowPlayerController::TestLookAtPlayer()
{
#if !UE_BUILD_SHIPPING
	FVector Eye;
	FRotator EyeRotation;
	GetPlayerViewPoint(Eye, EyeRotation);
	const ADimhallowCharacter* Nearest = nullptr;
	for (TActorIterator<ADimhallowCharacter> It(GetWorld()); It; ++It)
	{
		if (*It == GetPawn()) continue;
		if (!Nearest || FVector::DistSquared(Eye, It->GetActorLocation()) < FVector::DistSquared(Eye, Nearest->GetActorLocation())) Nearest = *It;
	}
	if (!Nearest) return;
	const UStaticMeshComponent* Held = Nearest->GetThirdPersonHeldMesh();
	const FVector Target = Held && Held->IsVisible() ? Held->Bounds.Origin : Nearest->GetActorLocation();
	SetControlRotation((Target - Eye).Rotation());
#endif
}

void ADimhallowPlayerController::TestReload()
{
#if !UE_BUILD_SHIPPING
	const auto* PlayerPawn = Cast<ADimhallowCharacter>(GetPawn());
	const UInventoryComponent* Inventory = PlayerPawn ? PlayerPawn->GetInventory() : nullptr;
	if (AItemBase* Item = Inventory ? Inventory->GetEquippedItem() : nullptr) Item->RequestReload();
#endif
}

void ADimhallowPlayerController::TestOpenSettings()
{
#if !UE_BUILD_SHIPPING
	if (!bMultiplayerMenuOpen) ToggleMultiplayerMenu();
	OpenSettings();
#endif
}
void ADimhallowPlayerController::TestUseItem()
{
#if !UE_BUILD_SHIPPING
	const auto* PlayerPawn = Cast<ADimhallowCharacter>(GetPawn());
	const UInventoryComponent* Inventory = PlayerPawn ? PlayerPawn->GetInventory() : nullptr;
	if (AItemBase* Item = Inventory ? Inventory->GetEquippedItem() : nullptr) { Item->RequestStartUse(); Item->RequestStopUse(); }
	// 맨손이면 주먹. 에디터 파이썬 명령 안에서는 서버 RPC가 로컬에서 실행되므로 다음 틱에 보냅니다
	else GetWorldTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this]()
	{
		if (ADimhallowCharacter* Puncher = Cast<ADimhallowCharacter>(GetPawn())) Puncher->TestPunch();
	}));
#endif
}

void ADimhallowPlayerController::TestClick()
{
#if !UE_BUILD_SHIPPING
	if (ADimhallowCharacter* PlayerPawn = Cast<ADimhallowCharacter>(GetPawn())) { PlayerPawn->UseItemPressed(); PlayerPawn->UseItemReleased(); }
#endif
}

void ADimhallowPlayerController::TestHoldUse(float Seconds)
{
#if !UE_BUILD_SHIPPING
	const auto* PlayerPawn = Cast<ADimhallowCharacter>(GetPawn());
	const UInventoryComponent* Inventory = PlayerPawn ? PlayerPawn->GetInventory() : nullptr;
	AItemBase* Item = Inventory ? Inventory->GetEquippedItem() : nullptr;
	if (!Item) return;
	Item->RequestStartUse();
	FTimerHandle Release;
	GetWorldTimerManager().SetTimer(Release, FTimerDelegate::CreateWeakLambda(Item, [Item]() { Item->RequestStopUse(); }), FMath::Max(Seconds, 0.01f), false);
#endif
}

void ADimhallowPlayerController::TestEscapeMenu()
{
#if !UE_BUILD_SHIPPING
	HandleEscapePressed();
#endif
}
void ADimhallowPlayerController::TestDragCorpse()
{
#if !UE_BUILD_SHIPPING
	ADimhallowCharacter* PlayerPawn = Cast<ADimhallowCharacter>(GetPawn());
	if (!PlayerPawn || !HasAuthority()) return;
	AMonsterBase* Best = nullptr;
	for (TActorIterator<AMonsterBase> It(GetWorld()); It; ++It)
		if (It->CanBeSoldAsCorpse() && (!Best || FVector::Dist(It->GetCorpseLocation(), PlayerPawn->GetActorLocation()) < FVector::Dist(Best->GetCorpseLocation(), PlayerPawn->GetActorLocation())))
			Best = *It;
	const bool bDone = Best && Best->HandleDragRequest(PlayerPawn);
	UE_LOG(LogDimhallow, Log, TEXT("[Test] Drag corpse %s: %s"), *GetNameSafe(Best), bDone ? TEXT("ok") : TEXT("refused"));
#endif
}

void ADimhallowPlayerController::TestGripShift(float X, float Y, float Z)
{
#if !UE_BUILD_SHIPPING
	if (auto* PlayerPawn = Cast<ADimhallowCharacter>(GetPawn())) PlayerPawn->DebugThirdPersonGripShift = FVector(X, Y, Z);
#endif
}

void ADimhallowPlayerController::TestGroundCut(float X, float Y, float HalfSize)
{
#if !UE_BUILD_SHIPPING
	if (UGroundCutSubsystem* Ground = UGroundCutSubsystem::Get(this)) Ground->AddCut(this, FTransform(FVector(X, Y, 0.0f)), FVector2D(HalfSize));
#endif
}

void ADimhallowPlayerController::TestCorpseLiftModules(int32 bOn)
{
#if !UE_BUILD_SHIPPING
	if (!HasAuthority()) return;
	if (ARoomBank* Bank = ARoomBank::Get(this)) Bank->SetCorpseLiftModules(bOn != 0);
#endif
}

void ADimhallowPlayerController::TestMonsterDrops(int32 bOn)
{
#if !UE_BUILD_SHIPPING
	if (!HasAuthority()) return;
	if (ARoomBank* Bank = ARoomBank::Get(this)) Bank->SetMonsterDrops(bOn != 0);
#endif
}

void ADimhallowPlayerController::TestMapMonitor()
{
#if !UE_BUILD_SHIPPING
	ADimhallowCharacter* PlayerPawn = Cast<ADimhallowCharacter>(GetPawn());
	TActorIterator<ALobbyMapMonitor> It(GetWorld());
	if (!PlayerPawn || !It) { UE_LOG(LogDimhallow, Log, TEXT("[Test] No lobby map monitor on this map")); return; }
	It->BeginLocalUse(PlayerPawn);
#endif
}

void ADimhallowPlayerController::TestCorpseLift()
{
#if !UE_BUILD_SHIPPING
	ADimhallowCharacter* PlayerPawn = Cast<ADimhallowCharacter>(GetPawn());
	if (!PlayerPawn || !HasAuthority()) return;
	// 숲 곳곳에 판매기 모듈이 있을 수 있어서 가장 가까운 리프트를 누릅니다
	ACorpseLiftActor* Nearest = nullptr;
	for (TActorIterator<ACorpseLiftActor> It(GetWorld()); It; ++It)
		if (!Nearest || FVector::Dist(It->GetActorLocation(), PlayerPawn->GetActorLocation()) < FVector::Dist(Nearest->GetActorLocation(), PlayerPawn->GetActorLocation())) Nearest = *It;
	if (!Nearest) { UE_LOG(LogDimhallow, Log, TEXT("[Test] No corpse lift on this map")); return; }
	const bool bDone = Nearest->HandleInteractionRequest(PlayerPawn);
	UE_LOG(LogDimhallow, Log, TEXT("[Test] Corpse lift %s: %s"), *Nearest->GetName(), bDone ? TEXT("ok") : TEXT("refused"));
#endif
}

void ADimhallowPlayerController::TestGrab(int32 bHold)
{
#if !UE_BUILD_SHIPPING
	// TestInteract와 같은 이유로 다음 틱에 누릅니다
	GetWorldTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this, bHold]()
	{
		ADimhallowCharacter* PlayerPawn = Cast<ADimhallowCharacter>(GetPawn());
		if (PlayerPawn && bHold) PlayerPawn->GrabPressed();
		else if (PlayerPawn) PlayerPawn->GrabReleased();
	}));
#endif
}

void ADimhallowPlayerController::TestDrop()
{
#if !UE_BUILD_SHIPPING
	// TestInteract와 같은 이유로 다음 틱에 누릅니다
	GetWorldTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this]()
	{
		if (auto* PlayerPawn = Cast<ADimhallowCharacter>(GetPawn())) { PlayerPawn->DropItemInput(); PlayerPawn->DropItemReleased(); }
	}));
#endif
}

void ADimhallowPlayerController::TestInteract()
{
#if !UE_BUILD_SHIPPING
	// 다음 틱에 누릅니다. 에디터 파이썬에서 보낸 명령은 RPC를 그 자리에서 로컬로 실행해 버리므로 그 호출 밖에서 실제 입력처럼 처리합니다
	GetWorldTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this]()
	{
		if (auto* PlayerPawn = Cast<ADimhallowCharacter>(GetPawn())) PlayerPawn->InteractInput();
	}));
#endif
}

void ADimhallowPlayerController::TestWellGhost()
{
#if !UE_BUILD_SHIPPING
	if (!HasAuthority() || !GetPawn()) return;
	AWellHauntActor* Nearest = nullptr;
	float Best = TNumericLimits<float>::Max();
	for (TActorIterator<AWellHauntActor> It(GetWorld()); It; ++It)
	{
		const float Distance = FVector::Dist(It->GetActorLocation(), GetPawn()->GetActorLocation());
		if (!It->HasWoken() && Distance < Best) { Best = Distance; Nearest = *It; }
	}
	if (Nearest)
	{
		Nearest->FillGaugeOnServer();
		return;
	}
	// 깨울 우물이 없으면 가장 가까운 감개를 끝까지 감아 올립니다(매달린 사람 구조 시험용)
	AWellWinchActor* Winch = nullptr;
	Best = TNumericLimits<float>::Max();
	for (TActorIterator<AWellWinchActor> It(GetWorld()); It; ++It)
	{
		const float Distance = FVector::Dist(It->GetActorLocation(), GetPawn()->GetActorLocation());
		if (Distance < Best) { Best = Distance; Winch = *It; }
	}
	if (Winch) Winch->SetRopeLengthOnServer(0.0f);
#endif
}

void ADimhallowPlayerController::TestWellCrate(float Length)
{
#if !UE_BUILD_SHIPPING
	if (!HasAuthority() || !GetPawn()) return;
	AWellWinchActor* Winch = nullptr;
	float Best = TNumericLimits<float>::Max();
	for (TActorIterator<AWellWinchActor> It(GetWorld()); It; ++It)
	{
		const float Distance = FVector::Dist(It->GetActorLocation(), GetPawn()->GetActorLocation());
		if (Distance < Best) { Best = Distance; Winch = *It; }
	}
	if (Winch) Winch->SetRopeLengthOnServer(Length);
#endif
}

void ADimhallowPlayerController::TestBuy(const FString& ItemName, int32 Count)
{
#if !UE_BUILD_SHIPPING
	ServerTestBuy(ItemName, Count);
#endif
}

void ADimhallowPlayerController::ServerTestBuy_Implementation(const FString& ItemName, int32 Count)
{
#if !UE_BUILD_SHIPPING
	const FString Path = FString::Printf(TEXT("/Game/Items/BP_Item_%s.BP_Item_%s_C"), *ItemName, *ItemName);
	UClass* ItemClass = LoadClass<AItemBase>(nullptr, *Path);
	ARoomBank* Bank = ARoomBank::Get(this);
	if (!ItemClass || !Bank)
	{
		UE_LOG(LogDimhallow, Warning, TEXT("[Test] TestBuy: %s not found"), *Path);
		return;
	}
	Bank->AddPurchase(ItemClass, FMath::Max(1, Count));
	UE_LOG(LogDimhallow, Log, TEXT("[Test] TestBuy: %s x%d"), *ItemName, FMath::Max(1, Count));
#endif
}

void ADimhallowPlayerController::TestLoadoutRoundTrip()
{
#if !UE_BUILD_SHIPPING
	ServerTestLoadoutRoundTrip();
#endif
}

void ADimhallowPlayerController::ServerTestLoadoutRoundTrip_Implementation()
{
#if !UE_BUILD_SHIPPING
	auto* Holder = Cast<ADimhallowCharacter>(GetPawn());
	ARoomBank* Bank = ARoomBank::Get(this);
	if (!Holder || !Holder->GetInventory() || !Bank) return;
	TSet<TWeakObjectPtr<APlayerState>> Me = { PlayerState.Get() };
	FShopRules::RecordLoadouts(GetWorld(), Me, false);
	UInventoryComponent* Inventory = Holder->GetInventory();
	for (int32 Slot = 0; Slot < Inventory->MaxSlots; ++Slot)
		if (AItemBase* Item = Inventory->GetSlotItem(Slot)) { Inventory->RemoveItem(Item); Item->Destroy(); }
	const FPlayerLoadout* Loadout = Bank->GetLedger()->FindLoadout(FShopRules::GetPlayerKey(PlayerState));
	UE_LOG(LogDimhallow, Log, TEXT("[Test] Loadout of %s: %d items"), *FShopRules::GetPlayerKey(PlayerState), Loadout ? Loadout->Items.Num() : -1);
	if (Loadout) FShopRules::RestoreLoadout(Holder, Loadout->Items);
#endif
}

void ADimhallowPlayerController::TestDepart()
{
#if !UE_BUILD_SHIPPING
	if (auto* Sessions = GetGameInstance()->GetSubsystem<UMultiplayerSessionSubsystem>(); Sessions && Sessions->CanStartGame()) Sessions->StartGame();
	else UE_LOG(LogDimhallow, Warning, TEXT("[Test] TestDepart: cannot start a game here"));
#endif
}

void ADimhallowPlayerController::TestGiveUp()
{
#if !UE_BUILD_SHIPPING
	auto* Sessions = GetGameInstance()->GetSubsystem<UMultiplayerSessionSubsystem>();
	UE_LOG(LogDimhallow, Log, TEXT("[Test] TestGiveUp: %d"), Sessions && Sessions->ReturnPartyToLobby());
#endif
}

void ADimhallowPlayerController::TestUpgradeHeld()
{
#if !UE_BUILD_SHIPPING
	ServerTestUpgradeHeld();
#endif
}

void ADimhallowPlayerController::ServerTestUpgradeHeld_Implementation()
{
#if !UE_BUILD_SHIPPING
	const auto* Holder = Cast<ADimhallowCharacter>(GetPawn());
	if (AItemBase* Item = Holder && Holder->GetInventory() ? Holder->GetInventory()->GetEquippedItem() : nullptr) Item->SetUpgradeLevel(Item->GetUpgradeLevel() + 1);
#endif
}

void ADimhallowPlayerController::TestLeaveKeep()
{
#if !UE_BUILD_SHIPPING
	auto* Sessions = GetGameInstance()->GetSubsystem<UMultiplayerSessionSubsystem>();
	UE_LOG(LogDimhallow, Log, TEXT("[Test] TestLeaveKeep: %d"), Sessions && Sessions->ReturnPartyToLobby(true));
#endif
}

void ADimhallowPlayerController::TestLogItems()
{
#if !UE_BUILD_SHIPPING
	ServerTestLogItems();
#endif
}

void ADimhallowPlayerController::ServerTestLogItems_Implementation()
{
#if !UE_BUILD_SHIPPING
	const auto* Holder = Cast<ADimhallowCharacter>(GetPawn());
	FString Items;
	if (const UInventoryComponent* Inventory = Holder ? Holder->GetInventory() : nullptr)
		for (int32 Slot = 0; Slot < Inventory->MaxSlots; ++Slot)
			if (const AItemBase* Item = Inventory->GetSlotItem(Slot)) Items += FString::Printf(TEXT("%s(lv%d) "), *Item->GetClass()->GetName(), Item->GetUpgradeLevel());
	const ARoomBank* Bank = ARoomBank::Get(this);
	UE_LOG(LogDimhallow, Log, TEXT("[Test] Items of %s on %s: %s/ money %d, quota rounds played %d"), *FShopRules::GetPlayerKey(PlayerState),
		*UGameplayStatics::GetCurrentLevelName(this), *Items, Bank ? Bank->GetMoney() : -1, Bank ? Bank->GetQuotaRoundsPlayed() : -1);
#endif
}

void ADimhallowPlayerController::TestGiveMoney(int32 Amount)
{
#if !UE_BUILD_SHIPPING
	ServerTestGiveMoney(Amount);
#endif
}

void ADimhallowPlayerController::ServerTestGiveMoney_Implementation(int32 Amount)
{
#if !UE_BUILD_SHIPPING
	ARoomBank* Bank = ARoomBank::Get(this);
	if (!Bank) return;
	if (Amount >= 0) Bank->AddMoney(Amount);
	else Bank->TrySpend(FMath::Min(-Amount, Bank->GetMoney()));
	UE_LOG(LogDimhallow, Log, TEXT("[Test] TestGiveMoney: %d / Room money: %d"), Amount, Bank->GetMoney());
#endif
}

void ADimhallowPlayerController::TestQuota(int32 Amount)
{
#if !UE_BUILD_SHIPPING
	ServerTestQuota(Amount);
#endif
}

void ADimhallowPlayerController::ServerTestQuota_Implementation(int32 Amount)
{
#if !UE_BUILD_SHIPPING
	if (ARoundState* Round = ARoundState::Find(GetWorld())) Round->AddQuotaProgress(Amount);
#endif
}

void ADimhallowPlayerController::TestFear(float Value)
{
#if !UE_BUILD_SHIPPING
	GetWorldTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this, Value]() { ServerTestFear(Value); }));
#endif
}

void ADimhallowPlayerController::ServerTestFear_Implementation(float Value)
{
#if !UE_BUILD_SHIPPING
	if (const ADimhallowCharacter* Own = Cast<ADimhallowCharacter>(GetPawn()); Own && Own->GetFear() && Value >= 0.0f)
		Own->GetFear()->ChangeFear(Value - Own->GetFear()->GetFear(), TEXT("test"));
	for (TActorIterator<ADimhallowCharacter> It(GetWorld()); It; ++It)
	{
		if (const UFearComponent* Fear = It->GetFear())
			UE_LOG(LogDimhallow, Log, TEXT("[Test] Fear %s fear %.1f lit %d music %d"), *It->GetName(), Fear->GetFear(), Fear->WasLit(), Fear->WasNearMusic());
	}
#endif
}

void ADimhallowPlayerController::TestMimicFake()
{
#if !UE_BUILD_SHIPPING
	// 마이크 없이 시험할 수 있게 사람 목소리 비슷한 소리(낮은 음 + 음절처럼 커졌다 작아짐)를 만듭니다
	UVoiceMimicRecorder* Recorder = UVoiceMimicRecorder::Get(this);
	if (!Recorder) return;
	const int32 Rate = UVoiceMimicRecorder::GetSampleRate();
	TArray<float> Samples;
	Samples.SetNumZeroed(Rate * 3 / 2);
	for (int32 I = 0; I < Samples.Num(); ++I)
	{
		const float T = float(I) / Rate;
		const float Pitch = 140.0f + 30.0f * FMath::Sin(2.0f * PI * 0.7f * T);
		float Wave = 0.0f;
		for (int32 H = 1; H <= 6; ++H) Wave += FMath::Sin(2.0f * PI * Pitch * H * T) / H;
		const float Syllable = FMath::Max(0.0f, FMath::Sin(2.0f * PI * 4.0f * T));
		Samples[I] = 0.25f * Wave * Syllable;
	}
	Recorder->AddTestSentence(Samples);
	UE_LOG(LogDimhallow, Log, TEXT("[Test] mimic sentences %d"), Recorder->GetNumSentences());
#endif
}

void ADimhallowPlayerController::TestMimic()
{
#if !UE_BUILD_SHIPPING
	// 콘솔에서 바로 보내면 서버로 가지 않을 때가 있어 다음 틱에 보냅니다 (TestFear와 같음)
	GetWorldTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this]() { ServerTestMimic(); }));
#endif
}

void ADimhallowPlayerController::ServerTestMimic_Implementation()
{
#if !UE_BUILD_SHIPPING
	if (const ADimhallowCharacter* Own = Cast<ADimhallowCharacter>(GetPawn()); Own && Own->GetFear())
		Own->GetFear()->StartSymptom(EFearSymptom::VoiceMimic);
#endif
}

void ADimhallowPlayerController::TestSymptom(int32 Symptom)
{
#if !UE_BUILD_SHIPPING
	GetWorldTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this, Symptom]() { ServerTestSymptom(Symptom); }));
#endif
}

void ADimhallowPlayerController::ServerTestSymptom_Implementation(int32 Symptom)
{
#if !UE_BUILD_SHIPPING
	if (const ADimhallowCharacter* Own = Cast<ADimhallowCharacter>(GetPawn()); Own && Own->GetFear() && Symptom >= 0 && Symptom <= int32(EFearSymptom::TeammateAsMonster))
		UE_LOG(LogDimhallow, Log, TEXT("[Test] Symptom %d started %d"), Symptom, Own->GetFear()->StartSymptom(EFearSymptom(Symptom)));
#endif
}

void ADimhallowPlayerController::TestSubMission(FName Event, int32 Amount)
{
#if !UE_BUILD_SHIPPING
	GetWorldTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this, Event, Amount]() { ServerTestSubMission(Event, Amount); }));
#endif
}

void ADimhallowPlayerController::ServerTestSubMission_Implementation(FName Event, int32 Amount)
{
#if !UE_BUILD_SHIPPING
	if (!Event.IsNone()) USubMission::Notify(this, Event, nullptr, Amount);
	if (const ARoundState* Round = ARoundState::Find(GetWorld()))
	{
		for (const FSubMissionStatus& Mission : Round->SubMissions)
			UE_LOG(LogDimhallow, Log, TEXT("[Test] SubMission %s %d/%d reward %d state %s"), *Mission.Title, Mission.Progress, Mission.Target, Mission.Reward, *UEnum::GetValueAsString(Mission.State));
		UE_LOG(LogDimhallow, Log, TEXT("[Test] Quota %d/%d"), Round->QuotaProgress, Round->Quota);
	}
#endif
}

void ADimhallowPlayerController::TestCommission(int32 Index)
{
#if !UE_BUILD_SHIPPING
	GetWorldTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this, Index]() { ServerTestCommission(Index); }));
#endif
}

void ADimhallowPlayerController::ServerTestCommission_Implementation(int32 Index)
{
#if !UE_BUILD_SHIPPING
	ARoundState* Round = ARoundState::Find(GetWorld());
	if (!Round) return;
	const bool bOk = Index < 0 ? Round->AbandonSubMission() : Round->AcceptSubMission(Index);
	UE_LOG(LogDimhallow, Log, TEXT("[Test] Commission %d: %s"), Index, bOk ? TEXT("ok") : TEXT("refused"));
	ServerTestSubMission_Implementation(NAME_None, 0);
#endif
}

bool ADimhallowPlayerController::CanUseCommissionTerminal() const
{
	const ADimhallowCharacter* User = Cast<ADimhallowCharacter>(GetPawn());
	if (!User || !User->CanPlay()) return false;
	// 클라이언트의 화면 조작만 믿지 않고, 서버에서 단말기 가까이 서 있는지 봅니다
	for (TActorIterator<ACommissionTerminal> It(GetWorld()); It; ++It)
		if (FVector::Dist(It->GetActorLocation(), User->GetActorLocation()) <= It->UseRange) return true;
	return false;
}

void ADimhallowPlayerController::ServerAcceptSubMission_Implementation(int32 Index)
{
	ARoundState* Round = ARoundState::Find(GetWorld());
	if (!Round || !CanUseCommissionTerminal()) return;
	if (Round->AcceptSubMission(Index)) UE_LOG(LogDimhallow, Log, TEXT("[Commission][Server] %s took commission %d"), *GetNameSafe(GetPawn()), Index);
}

void ADimhallowPlayerController::ServerAbandonSubMission_Implementation()
{
	ARoundState* Round = ARoundState::Find(GetWorld());
	if (!Round || !CanUseCommissionTerminal()) return;
	if (Round->AbandonSubMission()) UE_LOG(LogDimhallow, Log, TEXT("[Commission][Server] %s gave up the commission"), *GetNameSafe(GetPawn()));
}

void ADimhallowPlayerController::TestGrabbed(float Seconds)
{
#if !UE_BUILD_SHIPPING
	ADimhallowCharacter* Own = Cast<ADimhallowCharacter>(GetPawn());
	if (!Own || !HasAuthority()) return;
	AActor* Monster = nullptr;
	for (TActorIterator<AMonsterBase> It(GetWorld()); It; ++It) { Monster = *It; break; }
	Own->BeginExecutionOnServer(Monster ? Monster : static_cast<AActor*>(Own));
	FTimerHandle Release;
	GetWorldTimerManager().SetTimer(Release, FTimerDelegate::CreateWeakLambda(Own, [Own]() { Own->EndExecutionOnServer(); }), FMath::Max(Seconds, 0.01f), false);
#endif
}

void ADimhallowPlayerController::TestVoiceDecibels(float Decibels)
{
#if !UE_BUILD_SHIPPING
	// 다음 틱에 보냅니다. 에디터 파이썬에서 보낸 명령 안에서는 서버 RPC가 로컬에서 실행되기 때문입니다
	GetWorldTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this, Decibels]() { ServerTestVoiceDecibels(Decibels); }));
#endif
}

void ADimhallowPlayerController::ServerTestVoiceDecibels_Implementation(float Decibels)
{
#if !UE_BUILD_SHIPPING
	UVoiceChatComponent* Voice = GetPawn() ? GetPawn()->FindComponentByClass<UVoiceChatComponent>() : nullptr;
	if (Voice) Voice->DebugHearVoice(FMath::Pow(10.0f, Decibels / 20.0f));
	UE_LOG(LogDimhallow, Log, TEXT("[Test] TestVoiceDecibels %.1f dB (voice %s)"), Decibels, Voice ? TEXT("found") : TEXT("missing"));
#endif
}

void ADimhallowPlayerController::TestSelectSlot(int32 SlotIndex)
{
#if !UE_BUILD_SHIPPING
	// 다음 틱에 고릅니다. 에디터 파이썬에서 보낸 명령 안에서는 서버 RPC가 로컬에서 실행되기 때문입니다
	GetWorldTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this, SlotIndex]()
	{
		if (auto* PlayerPawn = Cast<ADimhallowCharacter>(GetPawn()))
			// 숫자 키와 같은 길로 보냅니다. 이미 든 칸이면 숫자 키는 넣어 버리므로 그대로 둡니다
			if (SlotIndex == INDEX_NONE || !PlayerPawn->IsInventorySlotSelected(SlotIndex)) PlayerPawn->SelectInventorySlot(SlotIndex);
	}));
#endif
}

void ADimhallowPlayerController::TestInsertKeycard()
{
#if !UE_BUILD_SHIPPING
	ServerTestInsertKeycard();
#endif
}

void ADimhallowPlayerController::ServerTestInsertKeycard_Implementation()
{
#if !UE_BUILD_SHIPPING
	for (TActorIterator<AExitGateActor> It(GetWorld()); It; ++It) It->DebugInsertKeycard();
#endif
}

void ADimhallowPlayerController::TestOvertimeMonster()
{
#if !UE_BUILD_SHIPPING
	ServerTestOvertimeMonster();
#endif
}

void ADimhallowPlayerController::ServerTestOvertimeMonster_Implementation()
{
#if !UE_BUILD_SHIPPING
	if (AMapGenDirector* Director = AMapGenDirector::Find(GetWorld()))
		UE_LOG(LogDimhallow, Log, TEXT("[Test] TestOvertimeMonster: %d"), Director->SpawnOvertimeMonster());
#endif
}

void ADimhallowPlayerController::TestPowerGenerators()
{
#if !UE_BUILD_SHIPPING
	ServerTestPowerGenerators();
#endif
}

void ADimhallowPlayerController::ServerTestPowerGenerators_Implementation()
{
#if !UE_BUILD_SHIPPING
	// 수리 미니게임의 "아주 좋음" 결과를 발전기가 다 켜질 때까지 넣습니다
	int32 Count = 0;
	for (TActorIterator<AGeneratorActor> It(GetWorld()); It; ++It)
	{
		It->DebugInstallBattery();
		for (int32 Guard = 0; Guard < 100 && !It->IsPowered(); ++Guard) It->ApplySkillResult(2);
		++Count;
	}
	UE_LOG(LogDimhallow, Log, TEXT("[Test] TestPowerGenerators: %d generators"), Count);
#endif
}

void ADimhallowPlayerController::TestRepairGenerator()
{
#if !UE_BUILD_SHIPPING
	ServerTestRepairGenerator();
#endif
}

void ADimhallowPlayerController::ServerTestRepairGenerator_Implementation()
{
#if !UE_BUILD_SHIPPING
	// 아직 꺼져 있는 가장 가까운 발전기의 수리 자리 앞으로 옮긴 뒤, 그 자리에서 E를 누른 것처럼 수리를 시작합니다
	auto* PlayerPawn = Cast<ADimhallowCharacter>(GetPawn());
	if (!PlayerPawn) return;
	AGeneratorActor* Nearest = nullptr;
	for (TActorIterator<AGeneratorActor> It(GetWorld()); It; ++It)
		if (!It->IsPowered() && (!Nearest || FVector::DistSquared(It->GetActorLocation(), PlayerPawn->GetActorLocation())
			< FVector::DistSquared(Nearest->GetActorLocation(), PlayerPawn->GetActorLocation()))) Nearest = *It;
	if (!Nearest)
	{
		UE_LOG(LogDimhallow, Warning, TEXT("[Test] TestRepairGenerator: no generator left to repair"));
		return;
	}
	const FTransform Spot = Nearest->GetRepairSpot();
	PlayerPawn->TeleportTo(Spot.GetLocation() - Spot.GetRotation().GetForwardVector() * 40.0f + FVector(0, 0, PlayerPawn->GetSimpleCollisionHalfHeight() + 5.0f),
		FRotator(0, Spot.Rotator().Yaw, 0));
	SetControlRotation(FRotator(-25.0f, Spot.Rotator().Yaw, 0));
	// 배터리가 없는 발전기는 앞으로 옮기기만 합니다. 배터리 넣기부터 직접 확인할 수 있습니다
	if (!Nearest->HasBattery())
	{
		UE_LOG(LogDimhallow, Log, TEXT("[Test] TestRepairGenerator: %s has no battery yet, moved there only"), *Nearest->GetName());
		return;
	}
	const bool bStarted = PlayerPawn->DebugStartRepair(Nearest);
	UE_LOG(LogDimhallow, Log, TEXT("[Test] TestRepairGenerator: %s %s"), *Nearest->GetName(), bStarted ? TEXT("started") : TEXT("could not start"));
#endif
}

void ADimhallowPlayerController::TestFailGenerator()
{
#if !UE_BUILD_SHIPPING
	ServerTestFailGenerator();
#endif
}

void ADimhallowPlayerController::ServerTestFailGenerator_Implementation()
{
#if !UE_BUILD_SHIPPING
	const auto* PlayerPawn = Cast<ADimhallowCharacter>(GetPawn());
	if (AGeneratorActor* Generator = PlayerPawn ? PlayerPawn->GetRepairGenerator() : nullptr) Generator->DebugFailCheck();
	else UE_LOG(LogDimhallow, Warning, TEXT("[Test] TestFailGenerator: not repairing a generator"));
#endif
}

void ADimhallowPlayerController::TestEscape()
{
#if !UE_BUILD_SHIPPING
	ServerTestEscape();
#endif
}

void ADimhallowPlayerController::ServerTestEscape_Implementation()
{
#if !UE_BUILD_SHIPPING
	if (auto* PlayerPawn = Cast<ADimhallowCharacter>(GetPawn())) PlayerPawn->EscapeOnServer();
#endif
}

void ADimhallowPlayerController::TestGoToModule(const FString& Name, int32 Number)
{
#if !UE_BUILD_SHIPPING
	ServerTestGoToModule(Name, Number);
#endif
}

void ADimhallowPlayerController::ServerTestGoToModule_Implementation(const FString& Name, int32 Number)
{
#if !UE_BUILD_SHIPPING
	APawn* PlayerPawn = GetPawn();
	const AMapGenDirector* Director = AMapGenDirector::Find(GetWorld());
	auto Report = [this](const FString& Text)
	{
		UE_LOG(LogDimhallow, Log, TEXT("[Test] TestGoToModule: %s"), *Text);
		ClientMessage(TEXT("TestGoToModule: ") + Text);
	};
	if (!Director || Director->GetAssignments().Num() == 0)
	{
		Report(TEXT("이 맵에는 생성된 모듈이 없습니다"));
		return;
	}
	if (!PlayerPawn)
	{
		Report(TEXT("옮길 캐릭터가 없습니다"));
		return;
	}

	// 이름이 똑같은 모듈을 먼저 찾고, 없으면 그 이름으로 시작하는 모듈(Forest → Forest_S/M/L)을 찾습니다. 슬롯 순서대로 셉니다.
	const TArray<FMapGenSlotAssignment>& Placed = Director->GetAssignments();
	TArray<const FMapGenSlotAssignment*> Matches;
	for (const FMapGenSlotAssignment& Module : Placed)
		if (Module.ModuleId.ToString().Equals(Name, ESearchCase::IgnoreCase)) Matches.Add(&Module);
	if (Matches.Num() == 0 && !Name.IsEmpty())
		for (const FMapGenSlotAssignment& Module : Placed)
			if (Module.ModuleId.ToString().StartsWith(Name, ESearchCase::IgnoreCase)) Matches.Add(&Module);

	if (!Matches.IsValidIndex(Number - 1))
	{
		// 이번 판에 깔린 모듈과 개수를 알려 주고 옮기지 않습니다.
		TMap<FName, int32> Counts;
		for (const FMapGenSlotAssignment& Module : Placed) ++Counts.FindOrAdd(Module.ModuleId);
		Counts.KeySort(FNameLexicalLess());
		TArray<FString> List;
		for (const TPair<FName, int32>& Count : Counts)
			List.Add(Count.Value > 1 ? FString::Printf(TEXT("%s x%d"), *Count.Key.ToString(), Count.Value) : Count.Key.ToString());
		const FString Modules = FString::Join(List, TEXT(", "));
		if (Name.IsEmpty())
		{
			Report(TEXT("이번 판 모듈: ") + Modules);
			return;
		}
		const FString Missing = Matches.Num() > 0
			? FString::Printf(TEXT("'%s'은(는) %d개뿐이라 %d번째가 없습니다"), *Name, Matches.Num(), Number)
			: FString::Printf(TEXT("'%s' 모듈이 이번 판에 없습니다"), *Name);
		Report(FString::Printf(TEXT("%s. 이동하지 않습니다. 이번 판 모듈: %s"), *Missing, *Modules));
		return;
	}

	// 모듈 한가운데는 건물 속일 수 있으니 가장자리 근처에 서서 가운데를 바라보게 합니다. 높이는 땅을 찾아 맞춥니다.
	// 작은 모듈은 가장자리 바로 바깥까지 숲이라 나무에 막히므로, 슬롯 안쪽 가장자리부터 바깥까지 여러 방향으로 빈 자리를 찾습니다.
	const FMapGenSlotAssignment& Target = *Matches[Number - 1];
	const FVector Center = Target.Transform.GetLocation();
	const FVector Back = -Target.Transform.GetRotation().GetForwardVector().GetSafeNormal2D();
	const float Half = AMapGenAnchorSlot::GetHalfExtentCm(Target.Size);
	FCollisionQueryParams Query(SCENE_QUERY_STAT(TestGoToModule), false, PlayerPawn);
	bool bMoved = false;
	FRotator View = FRotator::ZeroRotator;
	for (const float Distance : { Half - 200.0f, Half + 300.0f, Half * 0.5f, Half + 800.0f })
	{
		for (int32 Turn = 0; Turn < 8 && !bMoved; ++Turn)
		{
			FVector Stand = Center + Back.RotateAngleAxis(45.0f * Turn, FVector::UpVector) * Distance;
			FHitResult Ground;
			if (GetWorld()->LineTraceSingleByChannel(Ground, Stand + FVector(0, 0, 5000.0f), Stand - FVector(0, 0, 5000.0f), ECC_Visibility, Query))
				Stand = Ground.ImpactPoint;
			// 지붕 위에 서지 않게, 슬롯 바닥보다 3m 넘게 높은 곳은 건너뜁니다.
			if (Stand.Z > Center.Z + 300.0f) continue;
			View = (Center - Stand).GetSafeNormal2D().Rotation();
			bMoved = PlayerPawn->TeleportTo(Stand + FVector(0, 0, PlayerPawn->GetSimpleCollisionHalfHeight() + 5.0f), View);
		}
		if (bMoved) break;
	}
	SetControlRotation(View);
	ClientSetRotation(View);
	Report(FString::Printf(TEXT("%s (%d/%d, 슬롯 %d, 중심 %.0f %.0f %.0f, 방향 %.0f) %s"), *Target.ModuleId.ToString(), Number, Matches.Num(),
		Target.SlotIndex, Center.X, Center.Y, Center.Z, Target.Transform.Rotator().Yaw,
		bMoved ? TEXT("앞으로 이동했습니다") : TEXT("앞이 막혀 이동하지 못했습니다")));
#endif
}

void ADimhallowPlayerController::TestGoToExit()
{
#if !UE_BUILD_SHIPPING
	ServerTestGoToExit();
#endif
}

void ADimhallowPlayerController::ServerTestGoToExit_Implementation()
{
#if !UE_BUILD_SHIPPING
	// 탈출구 앞(리프트가 올라와 있으면 리프트 위 버튼 앞)으로 옮기고 그쪽을 바라보게 합니다
	auto* PlayerPawn = Cast<ADimhallowCharacter>(GetPawn());
	if (!PlayerPawn) return;
	AExitGateActor* Gate = nullptr;
	for (TActorIterator<AExitGateActor> It(GetWorld()); It; ++It)
		if (!Gate || FVector::DistSquared(It->GetActorLocation(), PlayerPawn->GetActorLocation())
			< FVector::DistSquared(Gate->GetActorLocation(), PlayerPawn->GetActorLocation())) Gate = *It;
	FVector Floor;
	FRotator View;
	if (!Gate || !Gate->GetTestStandSpot(Floor, View))
	{
		UE_LOG(LogDimhallow, Warning, TEXT("[Test] TestGoToExit: no exit found"));
		return;
	}
	const bool bMoved = PlayerPawn->TeleportTo(Floor + FVector(0, 0, PlayerPawn->GetSimpleCollisionHalfHeight() + 5.0f), FRotator(0, View.Yaw, 0));
	SetControlRotation(View);
	ClientSetRotation(View);
	UE_LOG(LogDimhallow, Log, TEXT("[Test] TestGoToExit: %s %s, unlocked %d, on lift %d"), *Gate->GetName(), bMoved ? TEXT("moved") : TEXT("blocked"),
		Gate->IsUnlocked(), Gate->IsOnLift(PlayerPawn));
#endif
}

void ADimhallowPlayerController::TestEncounter(int32 Dummies)
{
#if !UE_BUILD_SHIPPING
	ServerTestEncounter(Dummies);
#endif
}

void ADimhallowPlayerController::ServerTestEncounter_Implementation(int32 Dummies)
{
#if !UE_BUILD_SHIPPING
	UWorld* World = GetWorld();
	AEncounterDirector* Director = nullptr;

	for (TActorIterator<AEncounterDirector> It(World); It; ++It)
	{
		Director = *It;
		break;
	}

	// -1 puts the level back the way it was
	if (Dummies < 0)
	{
		if (Director)
		{
			Director->Destroy();
		}

		UE_LOG(LogDimhallow, Log, TEXT("[Test] TestEncounter: director off"));
		return;
	}

	// 맵 생성기가 이미 세워 둔 디렉터가 있으면 그것을 보기만 합니다. 없으면(테스트 레벨)
	// 생성기 자리에 세워서 플레이 영역이 실제 괴물 배치 영역과 같게 맞춥니다
	const AMapGenDirector* Generator = AMapGenDirector::Find(World);

	if (!Director)
	{
		Director = World->SpawnActor<AEncounterDirector>(AEncounterDirector::StaticClass(),
			Generator ? Generator->GetActorLocation() : FVector::ZeroVector, FRotator::ZeroRotator);
	}

	if (!Director)
	{
		UE_LOG(LogDimhallow, Warning, TEXT("[Test] TestEncounter: could not spawn the director"));
		return;
	}

	if (Generator)
	{
		Director->SetPlayArea(FVector2D(Generator->MonsterAreaHalfSize, Generator->MonsterAreaHalfSize));
	}

	Director->StartDirecting();
	Director->SetShowDebug(true);
	Director->SpawnDummies(Dummies);
	Director->SetTopDownView(true);
#endif
}

void ADimhallowPlayerController::TestEncounterTopDown(float WidthMetres)
{
#if !UE_BUILD_SHIPPING
	// the director only exists on the server, so this is for the host's own screen
	for (TActorIterator<AEncounterDirector> It(GetWorld()); It; ++It)
	{
		It->SetTopDownView(WidthMetres > 0.0f, WidthMetres);
		return;
	}

	UE_LOG(LogDimhallow, Warning, TEXT("[Test] TestEncounterTopDown: no director here. Run TestEncounter on the host first"));
#endif
}

void ADimhallowPlayerController::TestSpawnMonster(const FString& Kind, float Distance, bool bRemoveOthers)
{
#if !UE_BUILD_SHIPPING
	ServerTestSpawnMonster(Kind, Distance, bRemoveOthers);
#endif
}

void ADimhallowPlayerController::ServerTestSpawnMonster_Implementation(const FString& Kind, float Distance, bool bRemoveOthers)
{
#if !UE_BUILD_SHIPPING
	// 이름에 Kind가 들어간 괴물 종류를 찾아 앞에 새로 만듭니다
	const APawn* PlayerPawn = GetPawn();
	if (!PlayerPawn) return;
	UClass* MonsterClass = nullptr;
	for (TObjectIterator<UClass> It; It; ++It)
	{
		if (It->IsChildOf(AMonsterBase::StaticClass()) && !It->HasAnyClassFlags(CLASS_Abstract) && It->GetName().Contains(Kind)
			&& !It->GetName().StartsWith(TEXT("SKEL_")) && !It->GetName().StartsWith(TEXT("REINST_")))
		{
			// 같은 이름이면 C++ 클래스보다 블루프린트를 고릅니다
			if (!MonsterClass || MonsterClass->IsNative()) MonsterClass = *It;
		}
	}
	if (!MonsterClass && bRemoveOthers)
	{
		// TestClearMonsters: 아무것도 만들지 않고 전부 치웁니다
		int32 Removed = 0;
		for (TActorIterator<AMonsterBase> It(GetWorld()); It; ++It, ++Removed) It->Destroy();
		UE_LOG(LogDimhallow, Log, TEXT("[Test] TestClearMonsters: removed %d"), Removed);
		return;
	}
	if (!MonsterClass)
	{
		UE_LOG(LogDimhallow, Warning, TEXT("[Test] TestSpawnMonster: no monster kind matches '%s'. Try ShotFear, LightFear, LightSeeker or SoundSeeker"), *Kind);
		return;
	}

	FRotator View = GetControlRotation();
	View.Pitch = 0.0f;
	FVector Spot = PlayerPawn->GetActorLocation() + View.Vector() * Distance;
	FHitResult Ground;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(TestSpawnMonster), false, PlayerPawn);
	// 위에서 내려다보며 처음 닿는 것이 나무 꼭대기나 바위 위일 수 있어서, 지형(땅)에 닿을 때까지 그 사이 물체는 건너뜁니다.
	// 그다음 괴물이 실제로 걸을 수 있는 길(내비게이션) 위로 맞춥니다. 숲에서 나무 위에 소환돼 안 보이던 문제 때문입니다
	for (int32 Layer = 0; Layer < 8; ++Layer)
	{
		if (!GetWorld()->LineTraceSingleByChannel(Ground, Spot + FVector(0, 0, 5000), Spot - FVector(0, 0, 20000), ECC_Visibility, Query)) break;
		Spot = Ground.ImpactPoint;
		if (Ground.GetComponent() && Ground.GetComponent()->IsA<ULandscapeHeightfieldCollisionComponent>()) break;
		Query.AddIgnoredComponent(Ground.GetComponent());
	}
	if (const UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld()))
	{
		FNavLocation OnNav;
		if (Nav->ProjectPointToNavigation(Spot, OnNav, FVector(500.0f, 500.0f, 300.0f))) Spot = OnNav.Location;
	}
	const FRotator Facing(0.0f, (PlayerPawn->GetActorLocation() - Spot).Rotation().Yaw, 0.0f);

	const float HalfHeight = MonsterClass->GetDefaultObject<AMonsterBase>()->GetSimpleCollisionHalfHeight();
	const FVector Location = Spot + FVector(0, 0, HalfHeight + 10.0f);
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	AMonsterBase* Monster = GetWorld()->SpawnActor<AMonsterBase>(MonsterClass, Location, Facing, Params);

	if (bRemoveOthers)
	{
		for (TActorIterator<AMonsterBase> It(GetWorld()); It; ++It)
		{
			if (*It != Monster) It->Destroy();
		}
	}
	UE_LOG(LogDimhallow, Log, TEXT("[Test] TestSpawnMonster: %s %s %.0f cm ahead"), *MonsterClass->GetName(), Monster ? TEXT("placed") : TEXT("failed"), Distance);
#endif
}

void ADimhallowPlayerController::TestSantaShotFlee(int32 Rounds, float Delay)
{
#if !UE_BUILD_SHIPPING
	if (!HasAuthority() || Rounds <= 0) return;
	FTimerDelegate Next = FTimerDelegate::CreateUObject(this, &ADimhallowPlayerController::RunSantaShotFleeStep, Rounds, 0);
	if (Delay > 0.0f) GetWorldTimerManager().SetTimer(SantaFleeTimer, Next, Delay, false);
	else RunSantaShotFleeStep(Rounds, 0);
#endif
}

void ADimhallowPlayerController::RunSantaShotFleeStep(int32 RoundsLeft, int32 Step)
{
#if !UE_BUILD_SHIPPING
	APawn* PlayerPawn = GetPawn();
	if (!PlayerPawn) return;
	if (Step == 0)
	{
		// 앞 15m에 산타 하나만 둡니다
		ServerTestSpawnMonster_Implementation(TEXT("Kidnapper"), 1500.0f, true);
		SantaFleeTest = nullptr;
		for (TActorIterator<AMonsterBase> It(GetWorld()); It; ++It) { SantaFleeTest = *It; break; }
	}
	AMonsterBase* Santa = SantaFleeTest.Get();
	if (!Santa) return;
	if (Step == 1)
	{
		// 이 플레이어가 쏜 것처럼 맞힙니다
		SantaFleeStart = Santa->GetActorLocation();
		UGameplayStatics::ApplyDamage(Santa, 20.0f, this, PlayerPawn, UDamageType::StaticClass());
		UE_LOG(LogDimhallow, Log, TEXT("[Test] SantaShotFlee: shot at %.0f m, %d rounds left after this"), FVector::Dist2D(Santa->GetActorLocation(), PlayerPawn->GetActorLocation()) / 100.0f, RoundsLeft - 1);
	}
	if (Step >= 1 && Step % 2 == 1)
	{
		UE_LOG(LogDimhallow, Log, TEXT("[Test] SantaShotFlee: t+%.0f s, %.0f m from where it was shot, %.0f m from the shooter, %.0f cm/s, %.1f fps"),
			(Step - 1) * 0.5f, FVector::Dist2D(Santa->GetActorLocation(), SantaFleeStart) / 100.0f, FVector::Dist2D(Santa->GetActorLocation(), PlayerPawn->GetActorLocation()) / 100.0f,
			Santa->GetVelocity().Size2D(), 1.0f / FMath::Max(GetWorld()->GetDeltaSeconds(), 0.001f));
	}
	// 맞은 뒤 9초까지 보고 다음 판으로 넘어갑니다
	const bool bRoundOver = Step >= 19;
	if (bRoundOver && RoundsLeft <= 1) return;
	FTimerDelegate Next = FTimerDelegate::CreateUObject(this, &ADimhallowPlayerController::RunSantaShotFleeStep, bRoundOver ? RoundsLeft - 1 : RoundsLeft, bRoundOver ? 0 : Step + 1);
	GetWorldTimerManager().SetTimer(SantaFleeTimer, Next, bRoundOver ? 3.0f : 0.5f, false);
#endif
}

void ADimhallowPlayerController::TestClingMask(int32 bOnOther)
{
#if !UE_BUILD_SHIPPING
	ServerTestClingMask(bOnOther != 0);
#endif
}

void ADimhallowPlayerController::ServerTestClingMask_Implementation(bool bOnOther)
{
#if !UE_BUILD_SHIPPING
	ADimhallowCharacter* Me = Cast<ADimhallowCharacter>(GetPawn());
	if (Me && bOnOther)
	{
		ADimhallowCharacter* Other = nullptr;
		for (TActorIterator<ADimhallowCharacter> It(GetWorld()); It; ++It)
			if (*It != Me && (!Other || It->GetDistanceTo(Me) < Other->GetDistanceTo(Me))) Other = *It;
		Me = Other;
	}
	if (!Me || Me->GetClingingMask()) return;
	AFaceClingerMonster* Mask = nullptr;
	for (TActorIterator<AFaceClingerMonster> It(GetWorld()); It; ++It)
		if (!It->GetClingVictim() && (!Mask || It->GetDistanceTo(Me) < Mask->GetDistanceTo(Me))) Mask = *It;
	if (!Mask)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
		Mask = GetWorld()->SpawnActor<AFaceClingerMonster>(AFaceClingerMonster::StaticClass(), Me->GetActorLocation() + Me->GetActorForwardVector() * 300.0f, FRotator::ZeroRotator, Params);
	}
	if (Mask) Mask->LatchForTest(Me);
	UE_LOG(LogDimhallow, Log, TEXT("[Test] TestClingMask: %s"), Mask ? *Mask->GetName() : TEXT("no mask"));
#endif
}

void ADimhallowPlayerController::TestPullMask(int32 bHold)
{
#if !UE_BUILD_SHIPPING
	ADimhallowCharacter* Me = Cast<ADimhallowCharacter>(GetPawn());
	if (!Me) return;
	// 2: 거꾸로, 가장 가까운 동료가 내 얼굴의 가면을 떼기 시작합니다(방장에서만). 떼는 사람의 앞모습을 내 화면에서 보는 용도입니다
	if (bHold == 2)
	{
		AFaceClingerMonster* MyMask = Cast<AFaceClingerMonster>(Me->GetClingingMask());
		if (!HasAuthority() || !MyMask) return;
		ADimhallowCharacter* Helper = nullptr;
		for (TActorIterator<ADimhallowCharacter> It(GetWorld()); It; ++It)
			if (*It != Me && (!Helper || It->GetDistanceTo(Me) < Helper->GetDistanceTo(Me))) Helper = *It;
		if (Helper) MyMask->StartPullOnServer(Helper);
		return;
	}
	ADimhallowCharacter* Victim = nullptr;
	for (TActorIterator<ADimhallowCharacter> It(GetWorld()); It; ++It)
		if (*It != Me && It->GetClingingMask() && (!Victim || It->GetDistanceTo(Me) < Victim->GetDistanceTo(Me))) Victim = *It;
	Me->TestPullMask(bHold != 0 ? Victim : nullptr);
#endif
}

void ADimhallowPlayerController::ServerTestDown_Implementation()
{
#if !UE_BUILD_SHIPPING
    // 괴물 미통합 상태에서도 테스트 가능한 명시적 개발 옵션. 일반 실행에서는 사용 불가입니다.
    if (FParse::Param(FCommandLine::Get(), TEXT("EnableLifeTest")))
        if (auto* PlayerPawn = Cast<ADimhallowCharacter>(GetPawn())) PlayerPawn->DownPlayer();
#endif
}

void ADimhallowPlayerController::ReportLoadingReady()
{
	if (IsLocalPlayerController()) ServerReportLoadingReady();
}

void ADimhallowPlayerController::ServerReportLoadingReady_Implementation()
{
	bLoadingReady = true;
	UE_LOG(LogTemp, Display, TEXT("[Loading][Server] %s finished loading"), PlayerState ? *PlayerState->GetPlayerName() : *GetName());
}

void ADimhallowPlayerController::ServerSetMenuOpen_Implementation(bool bOpen)
{
    // Input ignore flags are local to each controller and do not replicate from its owning client.
    if (!IsLocalController() && bMultiplayerMenuOpen != bOpen)
    {
        bMultiplayerMenuOpen = bOpen;
        SetIgnoreMoveInput(bOpen);
        SetIgnoreLookInput(bOpen);
    }
    if (bOpen)
    {
        if (auto* PlayerPawn = Cast<ADimhallowCharacter>(GetPawn()))
        {
            PlayerPawn->StopRepairOnServer();
            if (auto* Inventory = PlayerPawn->GetInventory())
                if (auto* Item = Inventory->GetEquippedItem()) Item->CancelUseOnServer();
        }
    }
}

void ADimhallowPlayerController::TestInsertBattery()
{
#if !UE_BUILD_SHIPPING
	ServerTestInsertBattery();
#endif
}

void ADimhallowPlayerController::ServerTestInsertBattery_Implementation()
{
#if !UE_BUILD_SHIPPING
	auto* PlayerPawn = Cast<ADimhallowCharacter>(GetPawn());
	if (!PlayerPawn) return;
	AGeneratorActor* Nearest = nullptr;
	for (TActorIterator<AGeneratorActor> It(GetWorld()); It; ++It)
		if (!It->HasBattery() && (!Nearest || FVector::DistSquared(It->GetActorLocation(), PlayerPawn->GetActorLocation())
			< FVector::DistSquared(Nearest->GetActorLocation(), PlayerPawn->GetActorLocation()))) Nearest = *It;
	const bool bIn = Nearest && Nearest->InstallBattery(PlayerPawn);
	UE_LOG(LogDimhallow, Log, TEXT("[Test] TestInsertBattery: %s %s"), *GetNameSafe(Nearest), bIn ? TEXT("in") : TEXT("failed"));
#endif
}

void ADimhallowPlayerController::TestSpawnBattery(int32 Count)
{
#if !UE_BUILD_SHIPPING
	ServerTestSpawnBattery(Count);
#endif
}

void ADimhallowPlayerController::ServerTestSpawnBattery_Implementation(int32 Count)
{
#if !UE_BUILD_SHIPPING
	const APawn* PlayerPawn = GetPawn();
	if (!PlayerPawn) return;
	Count = FMath::Clamp(Count, 1, 10);
	// 내 앞 1.5 m 바닥에 옆으로 나란히 놓습니다. 바닥은 위에서 아래로 쏴서 찾습니다
	const FVector Forward = PlayerPawn->GetActorForwardVector().GetSafeNormal2D();
	const FVector Right = PlayerPawn->GetActorRightVector().GetSafeNormal2D();
	FCollisionQueryParams Params(SCENE_QUERY_STAT(TestSpawnBattery), false, PlayerPawn);
	int32 Spawned = 0;
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const FVector Above = PlayerPawn->GetActorLocation() + Forward * 150.0f + Right * (Index - (Count - 1) * 0.5f) * 45.0f + FVector(0, 0, 100);
		FHitResult Hit;
		if (!GetWorld()->LineTraceSingleByChannel(Hit, Above, Above - FVector(0, 0, 600), ECC_Visibility, Params)) continue;
		FActorSpawnParameters Spawn;
		Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		// 배터리 기준점은 바닥면 가운데라 맞은 지점에 그대로 세웁니다
		if (GetWorld()->SpawnActor<ABatteryItem>(ABatteryItem::StaticClass(), Hit.ImpactPoint, FRotator(0, PlayerPawn->GetActorRotation().Yaw + 90.0f, 0), Spawn)) ++Spawned;
	}
	UE_LOG(LogDimhallow, Log, TEXT("[Test] TestSpawnBattery: %d/%d"), Spawned, Count);
#endif
}

void ADimhallowPlayerController::TestPunchPose(float Seconds)
{
#if !UE_BUILD_SHIPPING
	if (ADimhallowCharacter* Puncher = Cast<ADimhallowCharacter>(GetPawn())) Puncher->PunchTestElapsed = Seconds;
#endif
}
