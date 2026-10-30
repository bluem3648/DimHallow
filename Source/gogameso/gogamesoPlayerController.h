// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "gogamesoPlayerController.generated.h"

class UInputMappingContext;
class UUserWidget;

/**
 *  Simple first person Player Controller
 *  Manages the input mapping context.
 *  Overrides the Player Camera Manager class.
 */
UCLASS(abstract, config="Game")
class GOGAMESO_API AgogamesoPlayerController : public APlayerController
{
	GENERATED_BODY()
	
public:

	/** Constructor */
	AgogamesoPlayerController();
    UFUNCTION(Exec) void TestDown();
    UFUNCTION(Server, Reliable) void ServerTestDown();

	// 로비와 게임 맵에서 공통으로 사용하는 메뉴입니다.
	void ToggleMultiplayerMenu();
	UFUNCTION(Server, Reliable) void ServerSetMenuOpen(bool bOpen);

protected:

	/** Input Mapping Contexts */
	UPROPERTY(EditAnywhere, Category="Input|Input Mappings")
	TArray<UInputMappingContext*> DefaultMappingContexts;

	/** Input Mapping Contexts */
	UPROPERTY(EditAnywhere, Category="Input|Input Mappings")
	TArray<UInputMappingContext*> MobileExcludedMappingContexts;

	/** Mobile controls widget to spawn */
	UPROPERTY(EditAnywhere, Category="Input|Touch Controls")
	TSubclassOf<UUserWidget> MobileControlsWidgetClass;

	/** Pointer to the mobile controls widget */
	UPROPERTY()
	TObjectPtr<UUserWidget> MobileControlsWidget;

	/** If true, the player will use UMG touch controls even if not playing on mobile platforms */
	UPROPERTY(EditAnywhere, Config, Category = "Input|Touch Controls")
	bool bForceTouchControls = false;

	/** Gameplay initialization */
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void PawnLeavingGame() override;
	// WBP_LobbyMenu를 Designer에서 편집하거나 다른 위젯 클래스로 교체할 수 있습니다.
	UPROPERTY(EditDefaultsOnly, Category="Multiplayer|UI")
	TSoftClassPtr<class ULobbyMenuWidget> MultiplayerMenuClass;
	UPROPERTY(Transient)
	TObjectPtr<class ULobbyMenuWidget> MultiplayerMenu;
	UPROPERTY(Transient) TObjectPtr<class UGeneratorRepairWidget> GeneratorRepairUI;
	/** Local lobby roster, separate from the interactive Tab menu. */
	UPROPERTY(Transient) TObjectPtr<class ULobbyHUDWidget> LobbyHUD;
	/** Local health, stamina and team presentation in gameplay maps. */
	UPROPERTY(Transient) TObjectPtr<class USurvivalHUDWidget> SurvivalHUD;
	bool bMultiplayerMenuOpen = false;

	/** Input mapping context setup */
	virtual void SetupInputComponent() override;

	/** Returns true if the player should use UMG touch controls */
	bool ShouldUseTouchControls() const;
};
