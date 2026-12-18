#include "Multiplayer/LoadingScreenSubsystem.h"
#include "Multiplayer/MultiplayerSessionSubsystem.h"
#include "Multiplayer/SLoadingScreen.h"
#include "Multiplayer/ViewRehearsalCamera.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Monster/MonsterBase.h"
#include "Misc/PackageName.h"
#include "UObject/UObjectGlobals.h"
#include "DimhallowPlayerController.h"
#include "Match/RoundState.h"
#include "MapGen/MapGenDirector.h"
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
#include "NiagaraSystem.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "UObject/UObjectIterator.h"
#include "NavigationSystem.h"
#include "NavMesh/RecastNavMesh.h"
#include "AudioDevice.h"

namespace
{
	/** Draws above every game widget, including the lobby menu. */
	constexpr int32 ScreenZOrder = 10000;

	/**
	 *  Share of the progress bar for each loading stage: waiting for the session (up to MapLoadStart),
	 *  loading the map (up to ReadyStart), then getting the world ready to play (up to 1)
	 */
	constexpr float MapLoadStart = 0.05f;
	constexpr float ReadyStart = 0.6f;

	/** Longest the screen waits for the progress bar to fill before fading out. */
	constexpr double MaxBarFillWait = 1.0;

	/** Loading screen of the game instance that owns the world. */
	ULoadingScreenSubsystem* FindLoadingScreen(const UWorld* World)
	{
		return World && World->GetGameInstance() ? World->GetGameInstance()->GetSubsystem<ULoadingScreenSubsystem>() : nullptr;
	}
}

#if !UE_BUILD_SHIPPING
/** Shows the loading screen without travelling, for checking its look. */
static FAutoConsoleCommandWithWorldAndArgs GLoadingPreviewCommand(
	TEXT("Dimhallow.Loading.Preview"),
	TEXT("Shows the loading screen without travelling. 'map' shows the map card, any other text is shown as the message. Remove it with Dimhallow.Loading.Hide"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		ULoadingScreenSubsystem* Loading = FindLoadingScreen(World);
		if (!Loading) return;
		if (Args.Num() == 1 && Args[0] == TEXT("map")) Loading->ShowMap(UMultiplayerSessionSubsystem::GetGameMapPath());
		else Loading->ShowMessage(FText::FromString(Args.Num() > 0 ? FString::Join(Args, TEXT(" ")) : FString(TEXT("방을 만드는 중"))));
	}));

/** Fades out a previewed loading screen. */
static FAutoConsoleCommandWithWorld GLoadingHideCommand(
	TEXT("Dimhallow.Loading.Hide"),
	TEXT("Fades out the loading screen"),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
	{
		if (ULoadingScreenSubsystem* Loading = FindLoadingScreen(World)) Loading->Hide();
	}));
#endif

ULoadingScreenSettings::ULoadingScreenSettings()
{
	CategoryName = TEXT("Game");
	// the generated forest map the game starts on (Project Settings > Game > Multiplayer Maps)
	FLoadingScreenMapInfo ForestMap;
	ForestMap.Map = TSoftObjectPtr<UWorld>(FSoftObjectPath(TEXT("/Game/MapGen/Level/Lv_MapGen_Main.Lv_MapGen_Main")));
	ForestMap.DisplayName = FText::FromString(TEXT("Forbidden Forest"));
	ForestMap.Image = TSoftObjectPtr<UTexture2D>(FSoftObjectPath(TEXT("/Game/UI/Loading/T_Map_ForbiddenForest.T_Map_ForbiddenForest")));
	Maps.Add(ForestMap);
	FLoadingScreenMapInfo TestMap;
	TestMap.Map = TSoftObjectPtr<UWorld>(FSoftObjectPath(FString(UMultiplayerSessionSubsystem::GameMap) + TEXT(".") + FPackageName::GetShortName(UMultiplayerSessionSubsystem::GameMap)));
	TestMap.DisplayName = FText::FromString(TEXT("테스트 맵"));
	Maps.Add(TestMap);
	// 로딩 게이지 위에 5초마다 하나씩 무작위로 나오는 팁입니다. 대놓고 알려주지 않고 돌려 말합니다
	for (const TCHAR* Tip : {
		TEXT("예로부터 미친 친구에게는 매가 약입니다."),
		TEXT("괴물도 총과 빠루는 아픈가 보군요."),
		TEXT("때로는 말이 화근이 될 수 있습니다."),
		TEXT("모든 것이 빛을 반기지는 않습니다."),
		TEXT("얼굴에 무언가 붙었다면, 혼자 떼려 애쓰지 마세요."),
		TEXT("친구의 얼굴이 낯설어 보인다면, 낯선 건 당신일지도 모릅니다."),
		TEXT("오래된 우물은 무언가를 품고 있습니다. 대가 없이 내주진 않지만요."),
		TEXT("기계는 서두르는 손을 싫어합니다."),
		TEXT("음악은 마음을 달래줍니다. 태엽이 다 풀리기 전까지는요.") })
	{
		Tips.Add(FText::FromString(Tip));
	}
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
	SetGameAudioLevel(1.0f);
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
	bGaveUpOnMapGen = false;
	BarFullTime = 0.0;
	AsyncLoadingMap.Empty();
	Progress = MakeShared<FLoadingProgress>();
	ShowTime = FPlatformTime::Seconds();
	AddToViewport();
	// the map loading behind the screen stays silent until the screen fades away
	SetGameAudioLevel(0.0f);
	// 화면이 가려진 동안은 셰이더를 최대한 빨리 컴파일합니다.
	FShaderPipelineCache::SetBatchMode(FShaderPipelineCache::BatchMode::Fast);
	UE_LOG(LogTemp, Display, TEXT("[Loading] Shown: %s"), *Message.ToString());
}

void ULoadingScreenSubsystem::SetGameAudioLevel(float Level)
{
	if (!GEngine) return;
	if (FAudioDeviceHandle Device = GEngine->GetMainAudioDevice())
	{
		Device->SetTransientPrimaryVolume(Level);
	}
}

void ULoadingScreenSubsystem::Hide()
{
	if (!bActive || bHiding) return;
	bHiding = true;
	// 시간 초과로 걷힐 때 뒤에서 틀던 이펙트가 남지 않게 합니다.
	StopRehearsal();
	SetFastNavigationBuild(GetGameInstance()->GetWorld(), false);
	if (Progress) Progress->SetTarget(1.0f);
	HideRequestTime = FPlatformTime::Seconds();
}

void ULoadingScreenSubsystem::HandlePreLoadMap(const FWorldContext& Context, const FString& LoadingMap)
{
	if (Context.OwningGameInstance != GetGameInstance() || !IsMoviePlayerEnabled()) return;
	// 로딩 화면을 요청하지 않은 맵 이동(로비→타이틀 등)에서는 무비 플레이어를 비워 둡니다.
	FLoadingScreenAttributes Attributes;
	if (bActive && !bHiding)
	{
		// 맵을 통째로 불러오는 동안에는 게임 스레드가 멈춰 실제 진행률을 알 수 없으므로 화면이 시간에 따라 추정합니다.
		if (Progress) Progress->BeginEstimate(MapLoadStart, ReadyStart - 0.05f);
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
	if (Progress)
	{
		Progress->EndEstimate();
		Progress->SetTarget(ReadyStart);
	}
	AsyncLoadingMap.Empty();
	ShaderWorkPeak = TextureWorkPeak = NavigationWorkPeak = 0;
	NavigationIdleSince = -1.0;
	EffectsCompiling.Reset();
	EffectsSkipped.Reset();
	StopRehearsal();
	RehearsalStart = 0.0;
	ViewRehearsalStart = 0.0;
	bViewsRehearsed = false;
	bFastNavigation = false;
	AddToViewport();
	bWaitingForWorld = true;
	WorldLoadedTime = FPlatformTime::Seconds();
}

int32 ULoadingScreenSubsystem::WarmUpEffects()
{
	int32 Remaining = 0;
	// 데디케이티드 서버는 이펙트를 그리지 않습니다.
	if (!GIsClient) return 0;
	// 늦게 불러온 이펙트도 잡도록 기다리는 동안 매번 다시 훑습니다. 이미 준비된 이펙트는 바로 넘어갑니다.
	for (TObjectIterator<UNiagaraSystem> It(RF_ClassDefaultObject | RF_ArchetypeObject); It; ++It)
	{
		UNiagaraSystem* Effect = *It;
		if (EffectsSkipped.Contains(Effect)) continue;
#if WITH_EDITORONLY_DATA
		// 에디터·에디터로 띄운 게임은 처음 켤 때 컴파일하므로 미리 컴파일합니다. 패키징한 게임은 미리 구워져 있습니다.
		if (Effect->HasOutstandingCompilationRequests(true))
		{
			if (!EffectsCompiling.Contains(Effect))
			{
				EffectsCompiling.Add(Effect);
				// 컴파일을 시작하지 못한 이펙트는 기존처럼 처음 켤 때 컴파일되도록 두고 기다리지 않습니다.
				if (!Effect->RequestCompile(false) && Effect->HasOutstandingCompilationRequests(true))
				{
					EffectsSkipped.Add(Effect);
					continue;
				}
			}
			else
			{
				Effect->PollForCompilationComplete();
			}
			if (Effect->HasOutstandingCompilationRequests(true))
			{
				++Remaining;
				continue;
			}
		}
#endif
		// 그리는 데 쓸 GPU 파이프라인(PSO)도 미리 만들어 둡니다. 없으면 처음 그릴 때 렌더 스레드가 기다립니다.
		// 한 번만 요청되고, 진행 중인 요청은 셰이더 단계의 PSO 수에 잡힙니다.
		Effect->PrecacheAssetPSOs();
	}
	return Remaining;
}

bool ULoadingScreenSubsystem::RehearseEffects(UWorld* World, APlayerController* PC)
{
	const ULoadingScreenSettings* Settings = GetDefault<ULoadingScreenSettings>();
	if (!GIsClient || Settings->EffectRehearsalTime <= 0.0f || !World || !PC || !PC->PlayerCameraManager) return true;
	const double Now = FPlatformTime::Seconds();
	if (RehearsalStart <= 0.0)
	{
		RehearsalStart = Now;
		// 화면에 걸리도록 카메라 바로 앞에 놓습니다. 로딩 화면이 가리고 있어서 플레이어에게는 보이지 않습니다.
		const FRotator ViewRotation = PC->PlayerCameraManager->GetCameraRotation();
		const FVector Location = PC->PlayerCameraManager->GetCameraLocation() + ViewRotation.Vector() * 150.0f;
		for (TObjectIterator<UNiagaraSystem> It(RF_ClassDefaultObject | RF_ArchetypeObject); It; ++It)
		{
			UNiagaraSystem* Effect = *It;
			if (EffectsSkipped.Contains(Effect) || !Effect->IsReadyToRun()) continue;
			if (UNiagaraComponent* Copy = UNiagaraFunctionLibrary::SpawnSystemAtLocation(World, Effect, Location, ViewRotation,
				FVector::OneVector, false, true, ENCPoolMethod::None, false))
				RehearsalEffects.Add(Copy);
		}
		UE_LOG(LogTemp, Display, TEXT("[Loading] Playing %d effects once behind the screen"), RehearsalEffects.Num());
	}
	if (Now - RehearsalStart < Settings->EffectRehearsalTime) return false;
	StopRehearsal();
	return true;
}

void ULoadingScreenSubsystem::SetFastNavigationBuild(UWorld* World, bool bFast)
{
	const int32 Jobs = GetDefault<ULoadingScreenSettings>()->NavigationJobsWhileLoading;
	if (bFastNavigation == bFast || (bFast && Jobs <= 0)) return;
	UNavigationSystemV1* Navigation = World ? FNavigationSystem::GetCurrent<UNavigationSystemV1>(World) : nullptr;
	if (!Navigation)
	{
		if (!bFast) bFastNavigation = false;
		return;
	}
	// 작업 스레드가 지형을 모으는 중에 게임 스레드도 모으기 시작하면 서로 부딪힙니다. 하던 조각이 끝난 순간에만 바꿉니다.
	if (bFast && Navigation->GetNumRunningBuildTasks() > 0) return;
	for (ANavigationData* Data : Navigation->NavDataSet)
	{
		ARecastNavMesh* Mesh = Cast<ARecastNavMesh>(Data);
		if (!Mesh) continue;
		const ARecastNavMesh* Default = Mesh->GetClass()->GetDefaultObject<ARecastNavMesh>();
		// 원래부터 여러 개씩 만드는 맵은 그대로 둡니다.
		if (!Default->bDoFullyAsyncNavDataGathering) continue;
		Mesh->bDoFullyAsyncNavDataGathering = !bFast;
		Mesh->SetMaxSimultaneousTileGenerationJobsCount(bFast ? Jobs : Default->GetMaxSimultaneousTileGenerationJobsCount());
	}
	bFastNavigation = bFast;
}

bool ULoadingScreenSubsystem::RehearseViews(UWorld* World, APlayerController* PC)
{
	const ULoadingScreenSettings* Settings = GetDefault<ULoadingScreenSettings>();
	if (bViewsRehearsed) return true;
	// 화면을 그리지 않는 실행(자동 테스트 등)과 맵 생성이 없는 맵은 넘어갑니다.
	const AMapGenDirector* MapGen = World ? AMapGenDirector::Find(World) : nullptr;
	if (!GIsClient || !FApp::CanEverRender() || Settings->MaxViewRehearsalTime <= 0.0f || !MapGen || !PC || !PC->PlayerCameraManager)
	{
		bViewsRehearsed = true;
		return true;
	}
	const double Now = FPlatformTime::Seconds();
	if (ViewRehearsalStart <= 0.0)
	{
		ViewRehearsalStart = Now;
		RehearsalViews.Reset();
		RehearsalViewFrames = 0;
		// 모듈 가운데에서 사방을 한 번씩 봅니다. 장면이 통째로 바뀐 첫 프레임에는 벽에 가린 것까지 모두 그려져서 건물 안팎이 함께 준비됩니다.
		for (const FMapGenSlotAssignment& Slot : MapGen->GetAssignments())
			for (int32 Side = 0; Side < 4; ++Side)
				RehearsalViews.Emplace(FRotator(-5.0f, Slot.Transform.Rotator().Yaw + 90.0f * Side, 0.0f), Slot.Transform.GetLocation() + FVector(0.0f, 0.0f, 250.0f));
		// 괴물은 종류마다 한 마리씩 앞에서 봅니다.
		TSet<const UClass*> Seen;
		for (TActorIterator<AMonsterBase> It(World); It; ++It)
		{
			if (It->IsHidden() || Seen.Contains(It->GetClass())) continue;
			Seen.Add(It->GetClass());
			const FVector Front = It->GetActorForwardVector();
			RehearsalViews.Emplace((-Front).Rotation(), It->GetActorLocation() + Front * 350.0f);
		}
		RehearsalCamera = Cast<UViewRehearsalCamera>(PC->PlayerCameraManager->AddNewCameraModifier(UViewRehearsalCamera::StaticClass()));
		UE_LOG(LogTemp, Display, TEXT("[Loading] Drawing %d places once behind the screen (%d monster kinds)"), RehearsalViews.Num(), Seen.Num());
	}
	else if (++RehearsalViewFrames >= Settings->ViewRehearsalFrames && RehearsalViews.Num() > 0)
	{
		RehearsalViewFrames = 0;
		RehearsalViews.Pop();
	}
	if (RehearsalViews.Num() == 0 || !RehearsalCamera || Now - ViewRehearsalStart >= Settings->MaxViewRehearsalTime)
	{
		UE_LOG(LogTemp, Display, TEXT("[Loading] Drew the map behind the screen in %.1f s, %d places left out"), Now - ViewRehearsalStart, RehearsalViews.Num());
		bViewsRehearsed = true;
		StopRehearsal();
		return true;
	}
	RehearsalCamera->Location = RehearsalViews.Last().GetLocation();
	RehearsalCamera->Rotation = RehearsalViews.Last().Rotator();
	PC->PlayerCameraManager->SetGameCameraCutThisFrame();
	return false;
}

void ULoadingScreenSubsystem::StopRehearsal()
{
	if (RehearsalCamera)
	{
		if (APlayerCameraManager* Camera = RehearsalCamera->GetTypedOuter<APlayerCameraManager>()) Camera->RemoveCameraModifier(RehearsalCamera);
		RehearsalCamera = nullptr;
	}
	RehearsalViews.Reset();
	for (const TWeakObjectPtr<UNiagaraComponent>& Effect : RehearsalEffects)
		if (Effect.IsValid()) Effect->DestroyComponent();
	RehearsalEffects.Reset();
}

bool ULoadingScreenSubsystem::IsWorldReady(double Waited, float& OutFraction)
{
	OutFraction = 0.0f;
	const ULoadingScreenSettings* Settings = GetDefault<ULoadingScreenSettings>();
	UWorld* World = GetGameInstance()->GetWorld();
	if (!World || !World->HasBegunPlay() || World->IsInSeamlessTravel()) return false;
	// 월드 시작 + 아래 여섯 단계를 똑같은 비중으로 진행률에 넣습니다.
	constexpr float StepCount = 7.0f;
	float Done = 1.0f;
	bool bReady = true;

	// 서브 레벨과 월드 파티션 셀
	bool bStreamed = !World->IsVisibilityRequestPending() && World->AreAlwaysLoadedLevelsLoaded();
	if (const UWorldPartitionSubsystem* Partition = World->GetSubsystem<UWorldPartitionSubsystem>())
		bStreamed &= Partition->IsStreamingCompleted();
	// 맵 생성이 있는 맵은 시드를 받고 모든 모듈이 보일 때까지 기다립니다. 오래 걸리면 포기하고 진행합니다.
	if (const AMapGenDirector* MapGen = AMapGenDirector::Find(World))
	{
		const bool bGenerated = MapGen->IsMapReady();
		if (!bGenerated && Waited >= Settings->MaxPlayerWait && !bGaveUpOnMapGen)
		{
			UE_LOG(LogTemp, Warning, TEXT("[Loading] Gave up waiting for map generation after %.1f s"), Waited);
			bGaveUpOnMapGen = true;
		}
		bStreamed &= bGenerated || Waited >= Settings->MaxPlayerWait;
	}
	Done += bStreamed ? 1.0f : 0.0f;
	bReady &= bStreamed;

	// 내 컨트롤러, 캐릭터, HUD. 게임 컨트롤러는 BeginPlay에서 HUD를 만듭니다.
	APlayerController* PC = GetGameInstance()->GetFirstLocalPlayerController(World);
	ADimhallowPlayerController* GamePC = Cast<ADimhallowPlayerController>(PC);
	const bool bLocalPlayer = PC && PC->HasActorBegunPlay() && PC->PlayerState
		&& (!GamePC || (PC->GetPawn() && PC->GetPawn()->HasActorBegunPlay()));
	Done += bLocalPlayer ? 1.0f : 0.0f;
	bReady &= bLocalPlayer;

	// Niagara 이펙트는 에디터·에디터로 띄운 게임에서 처음 켤 때 컴파일되어 그 프레임이 멈춥니다(샷건 첫 발 0.2초 등).
	// 서브 레벨까지 불러온 뒤 메모리에 있는 이펙트를 모두 미리 컴파일하고, 셰이더 단계에 함께 셉니다.
	const int32 EffectsPending = bStreamed ? WarmUpEffects() : 0;

	// 셰이더 컴파일과 텍스처 스트리밍은 각각 정해진 시간까지만 기다립니다. 진행률은 가장 많았을 때 대비 남은 양입니다.
	// 에셋 컴파일(화면의 "Preparing Shaders")이 남아 있으면 하늘 자리에 엔진 안내 문구가 그려지므로 함께 기다립니다.
	auto WorkStep = [&](int64 Remaining, int64& Peak, double Limit)
	{
		Peak = FMath::Max(Peak, Remaining);
		const bool bFinished = Remaining == 0 || Waited >= Limit;
		Done += bFinished ? 1.0f : 1.0f - float(Remaining) / float(Peak);
		bReady &= bFinished;
		return Remaining > 0;
	};
	const bool bShadersPending = WorkStep(int64(FShaderPipelineCache::NumPrecompilesRemaining()) + PipelineStateCache::NumActivePrecacheRequests()
		+ FAssetCompilingManager::Get().GetNumRemainingAssets() + EffectsPending, ShaderWorkPeak, Settings->MaxShaderWait);
	const bool bTexturesPending = WorkStep(IStreamingManager::Get().GetNumWantingResources(), TextureWorkPeak, Settings->MaxTextureWait);

	// 서버(호스트)는 맵이 준비된 뒤 괴물·플레이어 주변 내비메시를 실행 중에 만듭니다. 몇 초 동안 게임 스레드를 크게 잡아먹어서
	// 로딩 화면이 걷힌 직후 프레임이 떨어지므로, 다 만들 때까지 로딩 화면 뒤에서 기다립니다. 클라이언트는 내비메시가 없어 바로 넘어갑니다.
	// 괴물이 생긴 뒤 몇 프레임에 걸쳐 만들 영역을 등록하므로, 할 일이 없는 상태가 잠시 이어져야 끝난 것으로 봅니다.
	int64 NavigationRemaining = 0;
	if (UNavigationSystemV1* Navigation = bStreamed ? FNavigationSystem::GetCurrent<UNavigationSystemV1>(World) : nullptr)
	{
		if (!bReportedReady) SetFastNavigationBuild(World, true);
		NavigationRemaining = Navigation->GetNumRemainingBuildTasks() + (Navigation->IsNavigationBuildInProgress() ? 1 : 0);
		if (NavigationRemaining > 0) NavigationIdleSince = -1.0;
		else if (NavigationIdleSince < 0.0) NavigationIdleSince = Waited;
		if (NavigationRemaining == 0 && Waited - NavigationIdleSince < Settings->NavigationSettleTime) NavigationRemaining = 1;
	}
	else if (!bStreamed)
	{
		NavigationRemaining = 1;
	}
	const bool bNavigationPending = WorkStep(NavigationRemaining, NavigationWorkPeak, Settings->MaxNavigationWait);

	// 컴파일이 끝난 이펙트도 처음 그릴 때는 렌더 쪽 자원을 만드느라 한 프레임 멈춥니다(샷건 첫 발 30ms).
	// 나머지가 다 준비되면 로딩 화면 뒤 카메라 앞에서 모든 이펙트를 잠깐 한 번씩 틀어 미리 만들어 둡니다.
	// 둘러보기를 시작한 뒤에는 다시 부르지 않습니다. 이펙트를 치우면서 둘러보기까지 끝내 버립니다.
	if (bReady && ViewRehearsalStart <= 0.0) bReady &= RehearseEffects(World, PC);

	// 모듈과 괴물도 처음 그릴 때 한 번씩 멈춥니다(30~70ms). 로딩 화면 뒤에서 미리 한 번씩 그려 둡니다.
	// 둘러보는 동안 새로 생긴 셰이더·텍스처 일감 때문에 중간에 멈추지 않도록, 한 번 시작하면 끝까지 이어 갑니다.
	if (bReady || (ViewRehearsalStart > 0.0 && !bViewsRehearsed)) bReady &= RehearseViews(World, PC);

	// 여기까지 끝났으면 서버에 알리고, 게임 맵에서는 모든 플레이어를 기다립니다.
	if (bReady && GamePC && !bReportedReady)
	{
		SetFastNavigationBuild(World, false);
		GamePC->ReportLoadingReady();
		bReportedReady = true;
		UE_LOG(LogTemp, Display, TEXT("[Loading] Local player ready after %.1f s (gave up on shaders: %s, textures: %s, navigation: %s)"),
			Waited, bShadersPending ? TEXT("yes") : TEXT("no"), bTexturesPending ? TEXT("yes") : TEXT("no"), bNavigationPending ? TEXT("yes") : TEXT("no"));
	}
	const FString MapShortName = UGameplayStatics::GetCurrentLevelName(World, true);
	const bool bGameMap = MapShortName != FPackageName::GetShortName(UMultiplayerSessionSubsystem::LobbyMap)
		&& MapShortName != FPackageName::GetShortName(UMultiplayerSessionSubsystem::TitleMap);
	float PlayersDone = 1.0f;
	if (bGameMap)
	{
		const ARoundState* Round = ARoundState::Find(World);
		const bool bAllLoaded = (Round && Round->bAllPlayersLoaded) || Waited >= Settings->MaxPlayerWait;
		PlayersDone = bAllLoaded ? 1.0f : (Round && Round->ExpectedPlayers > 0 ? float(Round->LoadedPlayers) / Round->ExpectedPlayers : 0.0f);
		bReady &= bAllLoaded;
	}
	Done += PlayersDone;
	OutFraction = Done / StepCount;
	return bReady;
}

void ULoadingScreenSubsystem::HandleSeamlessTravelStart(UWorld* World, const FString& TravelMap)
{
	if (!World || !IsOwnWorld(World)) return;
	if (FPackageName::GetShortName(TravelMap) == FPackageName::GetShortName(UMultiplayerSessionSubsystem::LobbyMap))
		ShowMessage(FText::FromString(TEXT("방으로 돌아가는 중")));
	else
		ShowMap(TravelMap);
	// seamless 이동은 게임이 멈추지 않고 뒤에서 맵을 불러오므로 실제 진행률을 읽을 수 있습니다.
	AsyncLoadingMap = TravelMap;
	if (Progress) Progress->SetTarget(MapLoadStart);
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
	if (!bHiding && !bWaitingForWorld && !AsyncLoadingMap.IsEmpty() && Progress)
	{
		const float Percent = GetAsyncLoadPercentage(FName(*AsyncLoadingMap));
		if (Percent >= 0.0f) Progress->SetTarget(MapLoadStart + (ReadyStart - MapLoadStart) * Percent / 100.0f);
	}
	float ReadyFraction = 0.0f;
	const bool bWorldReady = !bHiding && bWaitingForWorld && IsWorldReady(Now - WorldLoadedTime, ReadyFraction);
	if (!bHiding && bWaitingForWorld && Progress) Progress->SetTarget(ReadyStart + (1.0f - ReadyStart) * ReadyFraction);
	if (bWorldReady)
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
	// 진행 막대가 100%까지 찬 뒤에 걷습니다. 막대가 늦어도 정해진 시간 이상은 기다리지 않습니다.
	if (BarFullTime <= 0.0 && (!Progress || Progress->GetShown() >= 1.0f || Now - HideRequestTime >= MaxBarFillWait)) BarFullTime = Now;
	const double FadeStart = BarFullTime <= 0.0 ? Now : FMath::Max3(HideRequestTime, ShowTime + Settings->MinimumDisplayTime, BarFullTime);
	const float Alpha = Settings->FadeOutTime > 0.0f ? 1.0f - float((Now - FadeStart) / Settings->FadeOutTime) : (Now >= FadeStart ? 0.0f : 1.0f);
	// the sound comes up as the screen fades out
	SetGameAudioLevel(1.0f - FMath::Clamp(Alpha, 0.0f, 1.0f));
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
		.MapImage(MapImage)
		.Tips(GetDefault<ULoadingScreenSettings>()->Tips)
		.TipInterval(GetDefault<ULoadingScreenSettings>()->TipInterval)
		.Progress(Progress);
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
