#include "Multiplayer/MultiplayerMapSettings.h"
#include "Multiplayer/MultiplayerSessionSubsystem.h"
#include "Misc/DelayedAutoRegister.h"
#include "Misc/PackageName.h"
#if WITH_EDITOR
#include "GameDelegates.h"
#endif

UMultiplayerMapSettings::UMultiplayerMapSettings()
{
	CategoryName = TEXT("Game");
	// 기본 맵인 숲은 무료입니다. 맵을 더 넣으면 여기(Project Settings > Game > Multiplayer Maps)에 한 줄씩 늘립니다
	FSelectableMapInfo Forest;
	Forest.Map = TSoftObjectPtr<UWorld>(FSoftObjectPath(TEXT("/Game/MapGen/Level/Lv_MapGen_Main.Lv_MapGen_Main")));
	Forest.UnlockPrice = 0;
	SelectableMaps.Add(Forest);
}

const FSelectableMapInfo* UMultiplayerMapSettings::FindSelectable(const FString& PackageName) const
{
	if (PackageName.IsEmpty()) return nullptr;
	return SelectableMaps.FindByPredicate([&PackageName](const FSelectableMapInfo& Info) { return Info.GetPackageName() == PackageName; });
}

FString UMultiplayerMapSettings::GetDefaultMapPackage() const
{
	for (const FSelectableMapInfo& Info : SelectableMaps)
		if (Info.UnlockPrice <= 0 && !Info.GetPackageName().IsEmpty()) return Info.GetPackageName();
	const FString Configured = GameMap.ToSoftObjectPath().GetLongPackageName();
	return Configured.IsEmpty() ? FString(UMultiplayerSessionSubsystem::GameMap) : Configured;
}

#if WITH_EDITOR
// 고를 수 있는 맵은 MapsToCook에 따로 적지 않아도 패키징에 들어가게 합니다
static FDelayedAutoRegisterHelper GCookSelectableMaps(EDelayedRegisterRunPhase::EndOfEngineInit, []
{
	FGameDelegates::Get().GetModifyCookDelegate().AddLambda([](TConstArrayView<const ITargetPlatform*>, TArray<FName>& PackagesToCook, TArray<FName>&)
	{
		for (const FSelectableMapInfo& Info : GetDefault<UMultiplayerMapSettings>()->SelectableMaps)
			if (!Info.GetPackageName().IsEmpty()) PackagesToCook.AddUnique(FName(*Info.GetPackageName()));
	});
});
#endif
