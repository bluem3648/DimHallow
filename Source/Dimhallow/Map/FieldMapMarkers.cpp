#include "Map/FieldMapMarkers.h"
#include "Camera/PlayerCameraManager.h"
#include "MapGen/MapGenDirector.h"
#include "Interaction/GeneratorActor.h"
#include "Interaction/ExitGateActor.h"
#include "Interaction/LandfillPitActor.h"
#include "Interaction/RitualAltarActor.h"
#include "Match/RoundState.h"
#include "Monster/MonsterBase.h"
#include "Monster/LightSeekerMonster.h"
#include "Monster/LightFearMonster.h"
#include "Monster/SoundSeekerMonster.h"
#include "Monster/SoundSeekerNestActor.h"
#include "Monster/ShotFearMonster.h"
#include "DimhallowCharacter.h"
#include "DimhallowPlayerState.h"
#include "EngineUtils.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Multiplayer/PlayerOptions.h"

#if !UE_BUILD_SHIPPING
// 괴물 표시는 설정에서 끄고 켭니다. 이 콘솔 변수는 개발 빌드에서만 쓰는 추가 스위치입니다.
static TAutoConsoleVariable<int32> CVarFieldMapShowMonsters(
	TEXT("Dimhallow.Map.ShowMonsters"), 1,
	TEXT("Development only: draws monsters on the field map. 0 hides them."));
#endif

FFieldMapArea UFieldMapSubsystem::GetArea(const TArray<FFieldMapMarker>& Markers) const
{
	FFieldMapArea Area;
	if (const AMapGenDirector* Director = AMapGenDirector::Find(GetWorld()))
	{
		Area.Center = FVector2D(Director->GetActorLocation());
		Area.HalfSize = Director->MapHalfSize;
		Area.FieldBand = Director->MapFieldBand;
		Area.Name = Director->MapName;
		Area.Seed = Director->GetActiveSeed();
		return Area;
	}
	// 생성 맵이 아닌 레벨에서는 표시할 것들을 모두 담는 정사각형을 씁니다.
	FBox2D Box(ForceInit);
	for (const FFieldMapMarker& Marker : Markers) Box += FVector2D(Marker.Location);
	if (Box.bIsValid)
	{
		Area.Center = Box.GetCenter();
		const float Half = FMath::Max(Box.GetExtent().GetMax() * 1.2f, 5000.0f);
		Area.HalfSize = FVector2D(Half, Half);
	}
	Area.FieldBand = 0.0f;
	Area.Name = NSLOCTEXT("FieldMap", "UnknownMap", "지도");
	return Area;
}

void UFieldMapSubsystem::GatherMarkers(const APlayerController* Viewer, TArray<FFieldMapMarker>& OutMarkers) const
{
	UWorld* World = GetWorld();
	if (!World) return;

	// 설정에서 괴물 표시를 끄면 발전기·탈출구·모듈이 무엇인지 숨기고 물음표로만 보여 줍니다
	const bool bHidePlaces = !UPlayerOptions::Get()->bShowMapMonsters;
	const FName UnknownIcon(TEXT("Unknown"));

	// 발전기와 탈출구는 실제 위치와 상태를 씁니다. 둘 다 거리와 상관없이 모두에게 복제됩니다.
	// 발전기는 발전기 의뢰를 받은 뒤에만 보입니다
	const ARoundState* Round = ARoundState::Find(World);
	const bool bShowGenerators = Round && Round->bGeneratorsOnMap;
	for (TActorIterator<AGeneratorActor> It(World); It && bShowGenerators; ++It)
	{
		FFieldMapMarker& Marker = OutMarkers.AddDefaulted_GetRef();
		Marker.Kind = EFieldMapMarkerKind::Generator;
		Marker.Location = It->GetActorLocation();
		Marker.Progress = It->GetRepairProgress();
		if (bHidePlaces) Marker.IconKey = UnknownIcon;
	}
	// 매립지 구덩이는 폐기물 의뢰를 받은 동안만 따로 표시합니다(의뢰 정보라 괴물 표시 설정과 상관없이 보입니다)
	const bool bShowLandfill = Round && Round->bLandfillOnMap;
	for (TActorIterator<ALandfillPitActor> It(World); It && bShowLandfill; ++It)
	{
		FFieldMapMarker& Marker = OutMarkers.AddDefaulted_GetRef();
		Marker.Kind = EFieldMapMarkerKind::Landfill;
		Marker.Location = It->GetActorLocation();
	}
	// 의식 제단도 의식 의뢰를 받은 동안만 표시합니다
	const bool bShowAltar = Round && Round->bAltarOnMap;
	for (TActorIterator<ARitualAltarActor> It(World); It && bShowAltar; ++It)
	{
		FFieldMapMarker& Marker = OutMarkers.AddDefaulted_GetRef();
		Marker.Kind = EFieldMapMarkerKind::Altar;
		Marker.Location = It->GetActorLocation();
	}
	// 축음기 의뢰를 받은 동안은 축음기가 있는 굴을 표시합니다
	const bool bShowNest = Round && Round->bSoundNestOnMap;
	for (TActorIterator<ASoundSeekerNestActor> It(World); It && bShowNest; ++It)
	{
		FFieldMapMarker& Marker = OutMarkers.AddDefaulted_GetRef();
		Marker.Kind = EFieldMapMarkerKind::SoundNest;
		Marker.Location = It->GetActorLocation();
	}
	// 탈출구는 이번 판에 팀의 누군가가 키카드를 주운 뒤에만 보입니다. 판 상태가 없는 시험 맵에서는 늘 보입니다
	const bool bShowExit = !Round || Round->bExitOnMap;
	for (TActorIterator<AExitGateActor> It(World); It && bShowExit; ++It)
	{
		FFieldMapMarker& Marker = OutMarkers.AddDefaulted_GetRef();
		Marker.Kind = EFieldMapMarkerKind::Exit;
		Marker.Location = It->GetActorLocation();
		Marker.bOpen = It->IsUnlocked();
		if (bHidePlaces) Marker.IconKey = UnknownIcon;
	}

	// 모듈은 생성된 배치에서 읽습니다. 시드가 같으면 모두 같은 배치입니다.
	// 숲 모듈(숲 자체)과 탈출구(위에서 탈출구 액터로 그림) 말고는 놓인 모듈을 모두 그립니다
	if (const AMapGenDirector* Director = AMapGenDirector::Find(World))
	{
		for (const FMapGenSlotAssignment& Slot : Director->GetAssignments())
		{
			if (Slot.Role == EMapGenModuleRole::Exit) continue;
			// 발전기 의뢰를 받은 뒤에는 실제 발전기가 수리 상태와 함께 그려지므로 자리 표시는 뺍니다
			if (Slot.Role == EMapGenModuleRole::Generator && bShowGenerators) continue;
			FFieldMapMarker Marker;
			Marker.Location = Slot.Transform.GetLocation();
			Marker.Size = AMapGenAnchorSlot::GetHalfExtentCm(Slot.Size) * 2.0f;
			// 쉘터(판을 시작하는 곳)는 예전 출발 지점과 같은 표시로 그리고, 괴물 표시 설정과 상관없이 늘 무엇인지 보여 줍니다
			if (Slot.Role == EMapGenModuleRole::Start || Slot.Role == EMapGenModuleRole::Shelter)
			{
				Marker.Kind = EFieldMapMarkerKind::Start;
				Marker.IconKey = TEXT("Start");
				if (Slot.Role == EMapGenModuleRole::Shelter) Marker.Label = Director->GetModuleMapLabel(Slot);
				OutMarkers.Add(Marker);
				continue;
			}
			// 나머지(일반 모듈, 의뢰 전의 발전기 자리)는 종류별 그림과 이름으로 그립니다
			const FName ModuleKind = Director->GetModuleKind(Slot);
			Marker.Kind = EFieldMapMarkerKind::Area;
			Marker.Label = Director->GetModuleMapLabel(Slot);
			Marker.IconKey = ModuleKind;
			// 공터는 이름 없이 모닥불 그림만 그립니다. 숲 모듈처럼 이름을 모르는 모듈은 표시하지 않습니다.
			if (Marker.Label.IsEmpty() && ModuleKind != TEXT("Clearing")) continue;
			if (bHidePlaces)
			{
				Marker.Label = FText::GetEmpty();
				Marker.IconKey = UnknownIcon;
			}
			OutMarkers.Add(Marker);
		}
	}

	// 플레이어: 내 위치는 내 폰에서 바로 읽어 부드럽게, 다른 사람은 플레이어 상태로 받은 위치를 씁니다.
	// 관전 중이면 지금 보고 있는 사람이 "나"입니다. 그 사람 위치와 화면 방향으로 표시합니다.
	const APawn* SelfPawn = Viewer ? Viewer->GetPawn() : nullptr;
	if (Viewer)
		if (const ADimhallowCharacter* Watched = Cast<ADimhallowCharacter>(Viewer->GetViewTarget()); Watched && Watched != SelfPawn)
			SelfPawn = Watched;
	const APlayerState* ViewerState = SelfPawn ? SelfPawn->GetPlayerState() : Viewer ? Viewer->PlayerState.Get() : nullptr;
	if (const AGameStateBase* GameState = World->GetGameState())
	{
		for (APlayerState* Player : GameState->PlayerArray)
		{
			const ADimhallowPlayerState* State = Cast<ADimhallowPlayerState>(Player);
			if (!State) continue;
			const bool bSelf = State == ViewerState;
			// 다른 플레이어 위치는 지도에 나오지 않습니다(12/15 회의). 나만 보입니다
			if (!bSelf) continue;
			FFieldMapMarker Marker;
			Marker.Number = State->GetMapNumber();
			if (bSelf && SelfPawn)
			{
				const ADimhallowCharacter* Own = Cast<ADimhallowCharacter>(SelfPawn);
				if (Own && Own->HasEscaped()) continue;
				Marker.Kind = EFieldMapMarkerKind::Self;
				Marker.Location = SelfPawn->GetActorLocation();
				Marker.Yaw = SelfPawn == Viewer->GetPawn() || !Viewer->PlayerCameraManager
					? Viewer->GetControlRotation().Yaw : Viewer->PlayerCameraManager->GetCameraRotation().Yaw;
				OutMarkers.Add(Marker);
				continue;
			}
			const EFieldMapPlayerStatus Status = State->GetMapStatus();
			if (Status == EFieldMapPlayerStatus::Hidden || Status == EFieldMapPlayerStatus::Escaped) continue;
			Marker.Kind = Status == EFieldMapPlayerStatus::Downed ? EFieldMapMarkerKind::DownedTeammate : EFieldMapMarkerKind::Teammate;
			// 폰이 이 컴퓨터에 보이면 그 위치가 더 최신입니다.
			const APawn* Pawn = State->GetPawn();
			Marker.Location = Pawn ? Pawn->GetActorLocation() : State->GetMapLocation();
			Marker.Yaw = State->GetMapYaw();
			OutMarkers.Add(Marker);
		}
	}

	GatherDebugMonsters(OutMarkers);
	OnGatherMarkers.Broadcast(Viewer, OutMarkers);
}

void UFieldMapSubsystem::GatherDebugMonsters(TArray<FFieldMapMarker>& OutMarkers) const
{
	// 설정의 "지도 괴물 표시"로 끄고 켭니다. 개발 빌드에서는 콘솔 변수로도 끌 수 있습니다.
	if (!UPlayerOptions::Get()->bShowMapMonsters) return;
#if !UE_BUILD_SHIPPING
	if (CVarFieldMapShowMonsters.GetValueOnGameThread() == 0) return;
#endif
	// 클라이언트에는 가까운 괴물만 복제되므로, 방장 화면에서 전부 보입니다.
	for (TActorIterator<AMonsterBase> It(GetWorld()); It; ++It)
	{
		FFieldMapMarker& Marker = OutMarkers.AddDefaulted_GetRef();
		Marker.Kind = EFieldMapMarkerKind::Monster;
		Marker.Location = It->GetActorLocation();
		Marker.Yaw = It->GetActorRotation().Yaw;
		// 종류별 그림. 모르는 괴물은 기본 표시로 그립니다.
		if (It->IsA<ALightSeekerMonster>()) Marker.IconKey = TEXT("MonsterLightSeeker");
		else if (It->IsA<ALightFearMonster>()) Marker.IconKey = TEXT("MonsterLightFear");
		else if (It->IsA<ASoundSeekerMonster>()) Marker.IconKey = TEXT("MonsterSoundSeeker");
		else if (It->IsA<AShotFearMonster>()) Marker.IconKey = TEXT("MonsterShotFear");
	}
}
