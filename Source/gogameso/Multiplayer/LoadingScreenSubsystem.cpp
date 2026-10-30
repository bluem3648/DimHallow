#include "Multiplayer/LoadingScreenSubsystem.h"
#include "Multiplayer/MultiplayerSessionSubsystem.h"
#include "Multiplayer/SLoadingScreen.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Misc/PackageName.h"
#include "gogamesoPlayerController.h"
#include "Match/RoundState.h"
#include "MoviePlayer.h"
#include "HAL/IConsoleManager.h"
#include "AssetCompilingManager.h"
#include "ContentStreaming.h"
#include "PipelineStateCache.h"
#include "ShaderPipelineCache.h"
#include "GameFramework/PlayerState.h"
#include "Camera/PlayerCameraManager.h"
#include "Kismet/GameplayStatics.h"
#include "WorldPartition/WorldPartitionSubsystem.h"

namespace
{
	/** Draws above every game widget, including the lobby menu. */
	constexpr int32 ScreenZOrder = 10000;

	/** Loading screen of the game instance that owns the world. */
	ULoadingScreenSubsystem* FindLoadingScreen(const UWorld* World)
	{
		return World && World->GetGameInstance() ? World->GetGameInstance()->GetSubsystem<ULoadingScreenSubsystem>() : nullptr;
	}
}

#if !UE_BUILD_SHIPPING
/** Shows the loading screen without travelling, for checking its look. */
static FAutoConsoleCommandWithWorldAndArgs GLoadingPreviewCommand(
	TEXT("gogameso.Loading.Preview"),
	TEXT("Shows the loading screen without travelling. 'map' shows the map card, any other text is shown as the message. Remove it with gogameso.Loading.Hide"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		ULoadingScreenSubsystem* Loading = FindLoadingScreen(World);
		if (!Loading) return;
		if (Args.Num() == 1 && Args[0] == TEXT("map")) Loading->ShowMap(UMultiplayerSessionSubsystem::GameMap);
		else Loading->ShowMessage(FText::FromString(Args.Num() > 0 ? FString::Join(Args, TEXT(" ")) : FString(TEXT("방을 만드는 중"))));
	}));

/** Fades out a previewed loading screen. */
static FAutoConsoleCommandWithWorld GLoadingHideCommand(
	TEXT("gogameso.Loading.Hide"),
	TEXT("Fades out the loading screen"),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
	{
		if (ULoadingScreenSubsystem* Loading = FindLoadingScreen(World)) Loading->Hide();
	}));
#endif

ULoadingScreenSettings::ULoadingScreenSettings()
{
	CategoryName = TEXT("Game");
	FLoadingScreenMapInfo TestMap;
	TestMap.Map = TSoftObjectPtr<UWorld>(FSoftObjectPath(FString(UMultiplayerSessionSubsystem::GameMap) + TEXT(".") + FPackageName::GetShortName(UMultiplayerSessionSubsystem::GameMap)));
	TestMap.DisplayName = FText::FromString(TEXT("테스트 맵"));
	Maps.Add(TestMap);
}

void ULoadingScreenSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	PreLoadHandle = FCoreUObjectDelegates::PreLoadMapWithContext.AddUObject(this, &ThisClass::HandlePreLoadMap);
	PostLoadHandle = FCoreUObjectDelegates::PostLoadMapWithWorld.AddUObject(this, &ThisClass::HandlePostLoadMap);
	SeamlessHandle = FWorldDelegates::OnSeamlessTravelStart.AddUObject(this, &ThisClass::HandleSeamlessTravelStart);
	TickHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &ThisClass::Tick));
}

void ULoadingScreenSubsystem::Deinitialize()
{
	FCoreUObjectDelegates::PreLoadMapWithContext.Remove(PreLoadHandle);
	FCoreUObjectDelegates::PostLoadMapWithWorld.Remove(PostLoadHandle);
	FWorldDelegates::OnSeamlessTravelStart.Remove(SeamlessHandle);
	FTSTicker::GetCoreTicker().RemoveTicker(TickHandle);
	RemoveFromViewport();
	bActive = false;
	Super::Deinitialize();
}

void ULoadingScreenSubsystem::ShowMessage(const FText& InMessage)
{
	Message = InMessage;
	bMapCard = false;
	MapImage = nullptr;
	BeginShow();
}

void ULoadingScreenSubsystem::ShowMap(const FString& MapPackage)
{
	const ULoadingScreenSettings* Settings = GetDefault<ULoadingScreenSettings>();
	const int32 Index = Settings->Maps.IndexOfByPredicate([&MapPackage](const FLoadingScreenMapInfo& Info)
	{
		return Info.Map.ToSoftObjectPath().GetLongPackageName() == MapPackage;
	});
	if (Settings->Maps.IsValidIndex(Index))
	{
		const FLoadingScreenMapInfo& Info = Settings->Maps[Index];
		MapLabel = FText::FromString(FString::Printf(TEXT("MAP %02d"), Index + 1));
		MapName = Info.DisplayName.IsEmpty() ? FText::FromString(FPackageName::GetShortName(MapPackage)) : Info.DisplayName;
		MapDescription = Info.Description;
		MapImage = Info.Image.LoadSynchronous();
	}
	else
	{
		MapLabel = FText::FromString(TEXT("MAP"));
		MapName = FText::FromString(FPackageName::GetShortName(MapPackage));
		MapDescription = FText::GetEmpty();
		MapImage = nullptr;
	}
	Message = FText::FromString(TEXT("게임을 불러오는 중"));
	bMapCard = true;
	BeginShow();
}

void ULoadingScreenSubsystem::BeginShow()
{
	bActive = true;
	bHiding = false;
	bWaitingForWorld = false;
	bReportedReady = false;
	ShowTime = FPlatformTime::Seconds();
	AddToViewport();
	// 화면이 가려진 동안은 셰이더를 최대한 빨리 컴파일합니다.
	FShaderPipelineCache::SetBatchMode(FShaderPipelineCache::BatchMode::Fast);
	UE_LOG(LogTemp, Display, TEXT("[Loading] Shown: %s"), *Message.ToString());
}

void ULoadingScreenSubsystem::Hide()
{
	if (!bActive || bHiding) return;
	bHiding = true;
	HideRequestTime = FPlatformTime::Seconds();
}

void ULoadingScreenSubsystem::HandlePreLoadMap(const FWorldContext& Context, const FString& LoadingMap)
{
	if (Context.OwningGameInstance != GetGameInstance() || !IsMoviePlayerEnabled()) return;
	// 로딩 화면을 요청하지 않은 맵 이동(로비→타이틀 등)에서는 무비 플레이어를 비워 둡니다.
	FLoadingScreenAttributes Attributes;
	if (bActive && !bHiding)
	{
		Attributes.bAutoCompleteWhenLoadingCompletes = true;
		Attributes.MinimumLoadingScreenDisplayTime = 0.0f;
		Attributes.WidgetLoadingScreen = MakeScreen();
	}
	GetMoviePlayer()->SetupLoadingScreen(Attributes);
	if (Attributes.IsValid()) UE_LOG(LogTemp, Display, TEXT("[Loading] Movie player covers the load of %s"), *LoadingMap);
}

void ULoadingScreenSubsystem::HandlePostLoadMap(UWorld* World)
{
	if (!bActive || !World || !IsOwnWorld(World)) return;
	// 맵을 불러오는 동안 뷰포트 위젯이 정리됐을 수 있으므로 다시 올립니다.
	// 화면은 월드가 실제로 플레이할 준비가 될 때까지 유지합니다.
	AddToViewport();
	bWaitingForWorld = true;
	WorldLoadedTime = FPlatformTime::Seconds();
}

bool ULoadingScreenSubsystem::IsWorldReady(double Waited)
{
	const ULoadingScreenSettings* Settings = GetDefault<ULoadingScreenSettings>();
	UWorld* World = GetGameInstance()->GetWorld();
	if (!World || !World->HasBegunPlay() || World->IsInSeamlessTravel()) return false;

	// 서브 레벨과 월드 파티션 셀
	if (World->IsVisibilityRequestPending() || !World->AreAlwaysLoadedLevelsLoaded()) return false;
	if (const UWorldPartitionSubsystem* Partition = World->GetSubsystem<UWorldPartitionSubsystem>())
		if (!Partition->IsStreamingCompleted()) return false;

	// 내 컨트롤러, 캐릭터, HUD. 게임 컨트롤러는 BeginPlay에서 HUD를 만듭니다.
	APlayerController* PC = GetGameInstance()->GetFirstLocalPlayerController(World);
	if (!PC || !PC->HasActorBegunPlay() || !PC->PlayerState) return false;
	AgogamesoPlayerController* GamePC = Cast<AgogamesoPlayerController>(PC);
	if (GamePC && (!PC->GetPawn() || !PC->GetPawn()->HasActorBegunPlay())) return false;

	// 셰이더 컴파일과 텍스처 스트리밍은 각각 정해진 시간까지만 기다립니다.
	// 에셋 컴파일(화면의 "Preparing Shaders")이 남아 있으면 하늘 자리에 엔진 안내 문구가 그려지므로 함께 기다립니다.
	const bool bShadersPending = FShaderPipelineCache::NumPrecompilesRemaining() > 0 || PipelineStateCache::NumActivePrecacheRequests() > 0
		|| FAssetCompilingManager::Get().GetNumRemainingAssets() > 0;
	if (bShadersPending && Waited < Settings->MaxShaderWait) return false;
	const bool bTexturesPending = IStreamingManager::Get().GetNumWantingResources() > 0;
	if (bTexturesPending && Waited < Settings->MaxTextureWait) return false;

	// 여기까지 끝났으면 서버에 알리고, 게임 맵에서는 모든 플레이어를 기다립니다.
	if (GamePC && !bReportedReady)
	{
		GamePC->ReportLoadingReady();
		bReportedReady = true;
		UE_LOG(LogTemp, Display, TEXT("[Loading] Local player ready after %.1f s (gave up on shaders: %s, textures: %s)"),
			Waited, bShadersPending ? TEXT("yes") : TEXT("no"), bTexturesPending ? TEXT("yes") : TEXT("no"));
	}
	const FString MapShortName = UGameplayStatics::GetCurrentLevelName(World, true);
	const bool bGameMap = MapShortName != FPackageName::GetShortName(UMultiplayerSessionSubsystem::LobbyMap)
		&& MapShortName != FPackageName::GetShortName(UMultiplayerSessionSubsystem::TitleMap);
	if (bGameMap && !ARoundState::AreAllPlayersLoaded(World) && Waited < Settings->MaxPlayerWait) return false;
	return true;
}

void ULoadingScreenSubsystem::HandleSeamlessTravelStart(UWorld* World, const FString& TravelMap)
{
	if (!World || !IsOwnWorld(World)) return;
	if (FPackageName::GetShortName(TravelMap) == FPackageName::GetShortName(UMultiplayerSessionSubsystem::LobbyMap))
		ShowMessage(FText::FromString(TEXT("방으로 돌아가는 중")));
	else
		ShowMap(TravelMap);
}

bool ULoadingScreenSubsystem::Tick(float DeltaTime)
{
	if (!bActive) return true;
	const ULoadingScreenSettings* Settings = GetDefault<ULoadingScreenSettings>();
	const double Now = FPlatformTime::Seconds();
	if (!bHiding && Now - ShowTime > Settings->MaximumDisplayTime)
	{
		UE_LOG(LogTemp, Warning, TEXT("[Loading] Not ready after %.0f s, removing the loading screen"), Settings->MaximumDisplayTime);
		Hide();
	}
	if (!bHiding && bWaitingForWorld && IsWorldReady(Now - WorldLoadedTime))
	{
		bWaitingForWorld = false;
		UE_LOG(LogTemp, Display, TEXT("[Loading] World ready %.1f s after the map loaded"), Now - WorldLoadedTime);
		Hide();
	}
	if (!bHiding) return true;
	// 이전 맵(어두운 게임 맵 등)에 맞춰진 자동 노출이 이어지면 화면이 걷힌 뒤에도 몇 초간 천천히 밝아집니다.
	// 화면이 걷히는 동안 매 프레임 카메라 컷을 걸어 노출을 새 맵에 바로 맞춥니다.
	if (UWorld* World = GetGameInstance()->GetWorld())
		if (APlayerController* PC = GetGameInstance()->GetFirstLocalPlayerController(World))
			if (PC->PlayerCameraManager) PC->PlayerCameraManager->SetGameCameraCutThisFrame();
	const double FadeStart = FMath::Max(HideRequestTime, ShowTime + Settings->MinimumDisplayTime);
	const float Alpha = Settings->FadeOutTime > 0.0f ? 1.0f - float((Now - FadeStart) / Settings->FadeOutTime) : (Now >= FadeStart ? 0.0f : 1.0f);
	if (Alpha <= 0.0f)
	{
		RemoveFromViewport();
		bActive = false;
		bHiding = false;
		bWaitingForWorld = false;
		MapImage = nullptr;
		FShaderPipelineCache::SetBatchMode(FShaderPipelineCache::BatchMode::Background);
		UE_LOG(LogTemp, Display, TEXT("[Loading] Hidden after %.1f s"), Now - ShowTime);
	}
	else if (ViewportScreen.IsValid())
	{
		ViewportScreen->SetRenderOpacity(FMath::Min(Alpha, 1.0f));
	}
	return true;
}

TSharedRef<SWidget> ULoadingScreenSubsystem::MakeScreen() const
{
	return SNew(SLoadingScreen)
		.Message(Message)
		.bMapCard(bMapCard)
		.MapLabel(MapLabel)
		.MapName(MapName)
		.MapDescription(MapDescription)
		.MapImage(MapImage);
}

void ULoadingScreenSubsystem::AddToViewport()
{
	RemoveFromViewport();
	UGameViewportClient* Viewport = GetGameInstance()->GetGameViewportClient();
	if (!Viewport) return;
	ViewportScreen = MakeScreen();
	Viewport->AddViewportWidgetContent(ViewportScreen.ToSharedRef(), ScreenZOrder);
}

void ULoadingScreenSubsystem::RemoveFromViewport()
{
	if (!ViewportScreen.IsValid()) return;
	if (UGameViewportClient* Viewport = GetGameInstance() ? GetGameInstance()->GetGameViewportClient() : nullptr)
		Viewport->RemoveViewportWidgetContent(ViewportScreen.ToSharedRef());
	ViewportScreen.Reset();
}

bool ULoadingScreenSubsystem::IsOwnWorld(const UWorld* World) const
{
	return World->GetGameInstance() == GetGameInstance();
}
