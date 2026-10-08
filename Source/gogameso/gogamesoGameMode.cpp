// Copyright Epic Games, Inc. All Rights Reserved.

#include "gogamesoGameMode.h"
#include "Multiplayer/MultiplayerSessionSubsystem.h"
#include "Engine/GameInstance.h"
#include "GameFramework/GameSession.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"

AgogamesoGameMode::AgogamesoGameMode()
{
	// stub
}

void AgogamesoGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	Super::InitGame(MapName, Options, ErrorMessage);
	// Steam 검색 메타데이터뿐 아니라 서버의 실제 로그인 정원도 제한합니다.
	if (GameSession)
	{
		GameSession->MaxPlayers = UMultiplayerSessionSubsystem::MaxRoomPlayers;
		GameSession->MaxSpectators = 0;
		GameSession->MaxSplitscreensPerConnection = 1;
	}
}

void AgogamesoGameMode::PreLogin(const FString& Options, const FString& Address,
	const FUniqueNetIdRepl& UniqueId, FString& ErrorMessage)
{
	Super::PreLogin(Options, Address, UniqueId, ErrorMessage);
	if (!ErrorMessage.IsEmpty()) return;
	if (auto* Sessions = GetGameInstance()->GetSubsystem<UMultiplayerSessionSubsystem>())
		if (!Sessions->CanAcceptPlayer(UniqueId.ToString())) ErrorMessage = TEXT("GameAlreadyStarted");
}

void AgogamesoGameMode::PostLogin(APlayerController* NewPlayer)
{
	Super::PostLogin(NewPlayer);
	if (NewPlayer && NewPlayer->PlayerState)
		if (auto* Sessions = GetGameInstance()->GetSubsystem<UMultiplayerSessionSubsystem>())
			Sessions->ConfirmPlayerArrival(NewPlayer->PlayerState->GetUniqueId().ToString());
}

APlayerController* AgogamesoGameMode::Login(UPlayer* NewPlayer, ENetRole InRemoteRole, const FString& Portal,
	const FString& Options, const FUniqueNetIdRepl& UniqueId, FString& ErrorMessage)
{
	// PreLogin을 통과한 직후 방장이 시작을 누른 경우도 실제 로그인 직전에 다시 검사합니다.
	if (auto* Sessions = GetGameInstance()->GetSubsystem<UMultiplayerSessionSubsystem>())
	{
		if (!Sessions->CanAcceptPlayer(UniqueId.ToString()))
		{
			ErrorMessage = TEXT("GameAlreadyStarted");
			return nullptr;
		}
	}
	return Super::Login(NewPlayer, InRemoteRole, Portal, Options, UniqueId, ErrorMessage);
}
