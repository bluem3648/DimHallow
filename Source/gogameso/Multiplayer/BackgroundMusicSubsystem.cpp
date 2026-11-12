#include "Multiplayer/BackgroundMusicSubsystem.h"
#include "Multiplayer/MultiplayerSessionSubsystem.h"
#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/PackageName.h"
#include "Sound/SoundBase.h"
#include "gogameso.h"

UBackgroundMusicSettings::UBackgroundMusicSettings()
{
	CategoryName = TEXT("Game");
	TitleMusic = TSoftObjectPtr<USoundBase>(FSoftObjectPath(TEXT("/Game/Audio/Music/SW_MusicTitle.SW_MusicTitle")));
	LobbyMusic = TSoftObjectPtr<USoundBase>(FSoftObjectPath(TEXT("/Game/Audio/Music/SW_MusicLobby.SW_MusicLobby")));
	GameAmbience = TSoftObjectPtr<USoundBase>(FSoftObjectPath(TEXT("/Game/Audio/Music/SW_AmbienceGame.SW_AmbienceGame")));
}

bool UBackgroundMusicSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UBackgroundMusicSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	// 음악은 각자 화면에서만 들으므로 화면이 없는 전용 서버에서는 틀지 않습니다.
	if (InWorld.GetNetMode() == NM_DedicatedServer) return;

	// 맵 이름으로 타이틀·로비·게임을 구분합니다. 에디터 실행(PIE)의 맵 이름 접두사는 떼고 비교합니다.
	const UBackgroundMusicSettings* Settings = GetDefault<UBackgroundMusicSettings>();
	const FString Map = UGameplayStatics::GetCurrentLevelName(&InWorld, true);
	const TSoftObjectPtr<USoundBase>& Pick =
		Map == FPackageName::GetShortName(UMultiplayerSessionSubsystem::TitleMap) ? Settings->TitleMusic :
		Map == FPackageName::GetShortName(UMultiplayerSessionSubsystem::LobbyMap) ? Settings->LobbyMusic :
		Settings->GameAmbience;
	USoundBase* Sound = Pick.LoadSynchronous();
	if (!Sound) return;

	// 맵이 끝나면 함께 사라지는 2D 소리로 틀고, 시작할 때 천천히 키웁니다.
	Music = UGameplayStatics::CreateSound2D(&InWorld, Sound, Settings->Volume, 1.f, 0.f, nullptr, false, false);
	if (Music) Music->FadeIn(Settings->FadeInTime, Settings->Volume);
	UE_LOG(Loggogameso, Log, TEXT("[Music] %s plays %s"), *Map, *GetNameSafe(Sound));
}

void UBackgroundMusicSubsystem::Deinitialize()
{
	if (Music)
	{
		Music->Stop();
		Music = nullptr;
	}
	Super::Deinitialize();
}
