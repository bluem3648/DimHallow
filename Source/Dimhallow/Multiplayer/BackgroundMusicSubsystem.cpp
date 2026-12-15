#include "Multiplayer/BackgroundMusicSubsystem.h"
#include "Multiplayer/MultiplayerSessionSubsystem.h"
#include "Multiplayer/PlayerOptions.h"
#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/PackageName.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"
#include "Dimhallow.h"

UBackgroundMusicSettings::UBackgroundMusicSettings()
{
	CategoryName = TEXT("Game");
	TitleMusic = TSoftObjectPtr<USoundBase>(FSoftObjectPath(TEXT("/Game/Audio/Music/Music_Title.Music_Title")));
	// the lobby is silent, and game maps have no music running all the time, only the forest coming and going
	OccasionalAmbience.Add(TSoftObjectPtr<USoundBase>(FSoftObjectPath(TEXT("/Game/Audio/Music/Amb_Forest_01.Amb_Forest_01"))));
	OccasionalAmbience.Add(TSoftObjectPtr<USoundBase>(FSoftObjectPath(TEXT("/Game/Audio/Music/Amb_Forest_02.Amb_Forest_02"))));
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
	const bool bTitle = Map == FPackageName::GetShortName(UMultiplayerSessionSubsystem::TitleMap);
	const bool bLobby = Map == FPackageName::GetShortName(UMultiplayerSessionSubsystem::LobbyMap);
	const TSoftObjectPtr<USoundBase>& Pick = bTitle ? Settings->TitleMusic : bLobby ? Settings->LobbyMusic : Settings->GameAmbience;

	// game maps: the forest comes and goes, starting after a short quiet
	if (!bTitle && !bLobby && Settings->OccasionalAmbience.Num() > 0)
	{
		InWorld.GetTimerManager().SetTimer(AmbienceTimer, this, &UBackgroundMusicSubsystem::PlayAmbienceStretch,
			FMath::FRandRange(3.0f, 8.0f), false);
	}

	USoundBase* Sound = Pick.LoadSynchronous();
	if (!Sound) return;
	// 방금 불러온 소리는 종류별 볼륨을 따르도록 틀기 전에 옮겨 둡니다.
	UPlayerOptions::SortSound(Sound);

	// 맵이 끝나면 함께 사라지는 2D 소리로 틀고, 시작할 때 천천히 키웁니다.
	Music = UGameplayStatics::CreateSound2D(&InWorld, Sound, Settings->Volume, 1.f, 0.f, nullptr, false, false);
	if (Music) Music->FadeIn(Settings->FadeInTime, Settings->Volume);
	UE_LOG(LogDimhallow, Log, TEXT("[Music] %s plays %s"), *Map, *GetNameSafe(Sound));
}

void UBackgroundMusicSubsystem::PlayAmbienceStretch()
{
	UWorld* World = GetWorld();
	const UBackgroundMusicSettings* Settings = GetDefault<UBackgroundMusicSettings>();
	if (!World || Settings->OccasionalAmbience.Num() == 0) return;

	USoundBase* Sound = Settings->OccasionalAmbience[FMath::RandRange(0, Settings->OccasionalAmbience.Num() - 1)].LoadSynchronous();
	const float Length = FMath::FRandRange(Settings->AmbienceLength.X, Settings->AmbienceLength.Y);
	if (Sound)
	{
		UPlayerOptions::SortSound(Sound);
		if (IsValid(Ambience)) Ambience->Stop();
		// a stretch from somewhere in the recording, faded in and out
		const float Duration = Sound->GetDuration();
		const float Start = Duration > Length && Duration < INDEFINITELY_LOOPING_DURATION ? FMath::FRandRange(0.0f, Duration - Length) : 0.0f;
		Ambience = UGameplayStatics::CreateSound2D(World, Sound, Settings->AmbienceVolume, 1.f, 0.f, nullptr, false, true);
		if (Ambience)
		{
			Ambience->FadeIn(Settings->AmbienceFadeTime, Settings->AmbienceVolume, Start);
			FTimerHandle FadeOut;
			World->GetTimerManager().SetTimer(FadeOut, FTimerDelegate::CreateWeakLambda(Ambience.Get(), [Fade = Settings->AmbienceFadeTime, Audio = Ambience.Get()]()
			{
				Audio->FadeOut(Fade, 0.0f);
			}), FMath::Max(Length - Settings->AmbienceFadeTime, 0.1f), false);
		}
		UE_LOG(LogDimhallow, Log, TEXT("[Music] ambience %s from %.0fs for %.0fs"), *GetNameSafe(Sound), Start, Length);
	}
	World->GetTimerManager().SetTimer(AmbienceTimer, this, &UBackgroundMusicSubsystem::PlayAmbienceStretch,
		Length + FMath::FRandRange(Settings->AmbienceGap.X, Settings->AmbienceGap.Y), false);
}

void UBackgroundMusicSubsystem::Deinitialize()
{
	if (Music)
	{
		Music->Stop();
		Music = nullptr;
	}
	if (IsValid(Ambience))
	{
		Ambience->Stop();
		Ambience = nullptr;
	}
	if (UWorld* World = GetWorld()) World->GetTimerManager().ClearTimer(AmbienceTimer);
	Super::Deinitialize();
}
