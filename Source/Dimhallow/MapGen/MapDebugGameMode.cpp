#include "MapGen/MapDebugGameMode.h"
#include "Dimhallow.h"
#include "MapGen/MapGenAnchorSlot.h"
#include "MapGen/MapGenModuleSet.h"
#include "Multiplayer/MultiplayerMapSettings.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/OutputDevice.h"
#include "UObject/ConstructorHelpers.h"
#include "UObject/Package.h"
#include "Interaction/GeneratorActor.h"

AMapDebugGameMode::AMapDebugGameMode()
{
	// 기본 게임 모드(BP_MultiplayerTestGameMode)는 폰과 컨트롤러만 정해 두므로, 그 둘을 그대로 가져와 같은 게임이 되게 합니다
	static ConstructorHelpers::FClassFinder<AGameModeBase> DefaultMode(TEXT("/Game/Maps/MultiplayerTest/BP_MultiplayerTestGameMode"));
	if (DefaultMode.Succeeded())
	{
		const AGameModeBase* Defaults = DefaultMode.Class->GetDefaultObject<AGameModeBase>();
		DefaultPawnClass = Defaults->DefaultPawnClass;
		PlayerControllerClass = Defaults->PlayerControllerClass;
		HUDClass = Defaults->HUDClass;
		PlayerStateClass = Defaults->PlayerStateClass;
		GameStateClass = Defaults->GameStateClass;
		SpectatorClass = Defaults->SpectatorClass;
	}
}

void AMapDebugGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	Super::InitGame(MapName, Options, ErrorMessage);

	DebugSeed = UGameplayStatics::GetIntOption(Options, TEXT("MapSeed"), 0);
	Overrides = ParseSlots(UGameplayStatics::ParseOption(Options, TEXT("MapSlots")));
	bNoMonsters = UGameplayStatics::HasOption(Options, TEXT("NoMonsters"));
	bBatteries = UGameplayStatics::HasOption(Options, TEXT("Batteries"));
}

void AMapDebugGameMode::StartPlay()
{
	// 액터의 BeginPlay는 Super::StartPlay 안에서 돌므로, 디렉터가 맵을 만들기 전에 설정을 넘겨 둡니다
	if (AMapGenDirector* Director = AMapGenDirector::Find(GetWorld()))
	{
		if (DebugSeed == 0) DebugSeed = FMath::RandRange(1, MAX_int32);
		Director->SetDebugLayout(DebugSeed, Overrides, bNoMonsters);
		Director->OnMapReady.AddUniqueDynamic(this, &AMapDebugGameMode::HandleMapReady);
		UE_LOG(LogDimhallow, Display, TEXT("[MapDebug] seed %d, slots \"%s\", monsters %s, batteries %s. Type MapDebug.Help for the commands"),
			DebugSeed, *WriteSlots(Overrides), bNoMonsters ? TEXT("off") : TEXT("on"), bBatteries ? TEXT("in") : TEXT("out"));
	}
	else
	{
		UE_LOG(LogDimhallow, Warning, TEXT("[MapDebug] This level has no map director, so there is nothing to debug"));
	}

	Super::StartPlay();
}

FString AMapDebugGameMode::MakeURL(const FString& MapPath, int32 InSeed, const TArray<FMapGenSlotOverride>& InOverrides, bool bInNoMonsters, bool bInBatteries)
{
	FString URL = MapPath + TEXT("?listen?game=MapDebug");
	if (InSeed != 0) URL += FString::Printf(TEXT("?MapSeed=%d"), InSeed);
	if (InOverrides.Num() > 0) URL += TEXT("?MapSlots=") + WriteSlots(InOverrides);
	if (bInNoMonsters) URL += TEXT("?NoMonsters");
	if (bInBatteries) URL += TEXT("?Batteries");
	return URL;
}

void AMapDebugGameMode::Reload() const
{
	UWorld* World = GetWorld();
	const FString MapPath = UWorld::RemovePIEPrefix(World->GetOutermost()->GetName());
	const FString URL = MakeURL(MapPath, DebugSeed, Overrides, bNoMonsters, bBatteries);
	UE_LOG(LogDimhallow, Display, TEXT("[MapDebug] Reloading: %s"), *URL);
	World->ServerTravel(URL);
}

TArray<FMapGenSlotOverride> AMapDebugGameMode::ParseSlots(const FString& Text)
{
	TArray<FMapGenSlotOverride> Result;
	TArray<FString> Pairs;
	Text.ParseIntoArray(Pairs, TEXT(","));
	for (const FString& Pair : Pairs)
	{
		FString Index, Module;
		if (!Pair.Split(TEXT("~"), &Index, &Module) || !Index.IsNumeric()) continue;
		FMapGenSlotOverride& Override = Result.AddDefaulted_GetRef();
		Override.SlotIndex = FCString::Atoi(*Index);
		Override.ModuleId = Module == TEXT("-") ? NAME_None : FName(*Module);
	}
	return Result;
}

FString AMapDebugGameMode::WriteSlots(const TArray<FMapGenSlotOverride>& InOverrides)
{
	TArray<FString> Pairs;
	for (const FMapGenSlotOverride& Override : InOverrides)
	{
		Pairs.Add(FString::Printf(TEXT("%d~%s"), Override.SlotIndex, Override.ModuleId.IsNone() ? TEXT("-") : *Override.ModuleId.ToString()));
	}
	return FString::Join(Pairs, TEXT(","));
}

// 콘솔 명령. 호스트(또는 혼자 하는 게임)의 콘솔에서 칩니다
namespace MapDebug
{
	void PrintLayout(UWorld* World);
}

int32 AMapDebugGameMode::InstallAllBatteries() const
{
	int32 Count = 0;
	for (TActorIterator<AGeneratorActor> It(GetWorld()); It; ++It)
	{
		if (It->HasBattery()) continue;
		It->DebugInstallBattery();
		++Count;
	}
	UE_LOG(LogDimhallow, Display, TEXT("[MapDebug] Put batteries into %d generators"), Count);
	return Count;
}

void AMapDebugGameMode::HandleMapReady(int32 Seed)
{
	// 발전기는 모듈 레벨 안에 있으므로, 모듈이 다 불러와진 지금 넣습니다
	if (bBatteries) InstallAllBatteries();
	MapDebug::PrintLayout(GetWorld());
}

namespace MapDebug
{
	static const TCHAR* GradeName(EMapGenSlotSize Size)
	{
		static const TCHAR* Names[] = { TEXT("S"), TEXT("M"), TEXT("L") };
		return Names[static_cast<uint8>(Size)];
	}

	static const TCHAR* RoleName(EMapGenModuleRole Role)
	{
		switch (Role)
		{
		case EMapGenModuleRole::Exit: return TEXT("출구");
		case EMapGenModuleRole::Generator: return TEXT("발전기");
		case EMapGenModuleRole::Start: return TEXT("시작");
		case EMapGenModuleRole::Shelter: return TEXT("쉘터");
		default: return TEXT("일반");
		}
	}

	/** Anchor slots of the level, in SlotIndex order */
	static TArray<AMapGenAnchorSlot*> GetSlots(UWorld* World)
	{
		TArray<AMapGenAnchorSlot*> Slots;
		for (TActorIterator<AMapGenAnchorSlot> It(World); It; ++It) Slots.Add(*It);
		Slots.Sort([](const AMapGenAnchorSlot& A, const AMapGenAnchorSlot& B) { return A.SlotIndex < B.SlotIndex; });
		return Slots;
	}

	/** The debug game mode, or null after telling how to start it */
	static AMapDebugGameMode* GetMode(UWorld* World, FOutputDevice& Ar)
	{
		AMapDebugGameMode* Mode = World ? Cast<AMapDebugGameMode>(World->GetAuthGameMode()) : nullptr;
		if (!Mode) Ar.Log(TEXT("맵 디버그 모드가 아닙니다. 호스트에서 MapDebug.Start 를 먼저 실행하세요"));
		return Mode;
	}

	/** Prints the current layout, or the layout another seed would give */
	static void List(const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
	{
		const AMapGenDirector* Director = AMapGenDirector::Find(World);
		if (!Director || !Director->ModuleSet)
		{
			Ar.Log(TEXT("이 레벨에는 맵 디렉터가 없습니다"));
			return;
		}

		const int32 PreviewSeed = Args.Num() > 0 ? FCString::Atoi(*Args[0]) : 0;
		const TArray<FMapGenSlotAssignment> Layout = PreviewSeed != 0 ? Director->ComputeAssignments(PreviewSeed) : Director->GetAssignments();
		Ar.Logf(TEXT("=== 시드 %d 배치 %s(* = 필수 모듈 가능 슬롯, [지정] = 직접 넣은 모듈) ==="), PreviewSeed != 0 ? PreviewSeed : Director->GetActiveSeed(),
			PreviewSeed != 0 ? TEXT("미리보기 ") : TEXT(""));

		for (const AMapGenAnchorSlot* Slot : GetSlots(World))
		{
			const FMapGenSlotAssignment* Entry = Layout.FindByPredicate([&](const FMapGenSlotAssignment& A) { return A.SlotIndex == Slot->SlotIndex; });
			const bool bForced = Director->GetSlotOverrides().ContainsByPredicate([&](const FMapGenSlotOverride& O) { return O.SlotIndex == Slot->SlotIndex; });
			const FVector Where = Slot->GetActorLocation();
			Ar.Logf(TEXT("  %s-%02d%s  %-28s %s%s  (%.0f, %.0f)m"), GradeName(Slot->SizeGrade), Slot->SlotIndex, Slot->bCanHostRequired ? TEXT("*") : TEXT(" "),
				Entry ? *Entry->ModuleId.ToString() : TEXT("(빈 자리)"), Entry ? RoleName(Entry->Role) : TEXT(""), bForced ? TEXT(" [지정]") : TEXT(""),
				Where.X / 100.0f, Where.Y / 100.0f);
		}
	}

	/** Prints the modules that fit a slot, or every module by size */
	static void Modules(const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
	{
		const AMapGenDirector* Director = AMapGenDirector::Find(World);
		if (!Director || !Director->ModuleSet)
		{
			Ar.Log(TEXT("이 레벨에는 맵 디렉터가 없습니다"));
			return;
		}

		const AMapGenAnchorSlot* Slot = nullptr;
		if (Args.Num() > 0)
		{
			const int32 Index = FCString::Atoi(*Args[0]);
			for (const AMapGenAnchorSlot* Each : GetSlots(World)) if (Each->SlotIndex == Index) Slot = Each;
			if (!Slot)
			{
				Ar.Logf(TEXT("슬롯 %d 이(가) 없습니다"), Index);
				return;
			}
			Ar.Logf(TEXT("=== 슬롯 %s-%02d 에 넣을 수 있는 모듈 (크기 %s) ==="), GradeName(Slot->SizeGrade), Slot->SlotIndex, GradeName(Slot->SizeGrade));
		}
		else
		{
			Ar.Log(TEXT("=== 모든 모듈 (크기가 같은 슬롯에만 들어갑니다) ==="));
		}

		for (const FMapGenModuleEntry& Module : Director->ModuleSet->Modules)
		{
			if (Slot && Module.Size != Slot->SizeGrade) continue;
			Ar.Logf(TEXT("  %-28s %s  %s  가중치 %.1f  최대 %d개%s"), *Module.Id.ToString(), GradeName(Module.Size), RoleName(Module.Role), Module.Weight,
				Module.MaxCount, Module.Level.IsNull() ? TEXT("  (레벨 없음, 못 넣음)") : TEXT(""));
		}
		if (Slot && !Slot->bCanHostRequired)
		{
			Ar.Log(TEXT("  참고: 이 슬롯은 원래 필수 모듈(출구·발전기·시작·쉘터)을 받지 않지만, 디버그로는 넣을 수 있습니다"));
		}
	}

	/** Prints the current layout to the log */
	void PrintLayout(UWorld* World)
	{
		List(TArray<FString>(), World, *GLog);
		GLog->Log(TEXT("맵 디버그 명령은 MapDebug.Help 로 볼 수 있습니다"));
	}

	static FAutoConsoleCommandWithWorldArgsAndOutputDevice HelpCommand(TEXT("MapDebug.Help"), TEXT("맵 디버그 명령 목록"),
		FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateLambda([](const TArray<FString>&, UWorld*, FOutputDevice& Ar)
	{
		Ar.Log(TEXT("=== 맵 디버그 (호스트 콘솔) ==="));
		Ar.Log(TEXT("  MapDebug.Start [시드]          생성 맵을 디버그 모드로 엽니다 (0이나 생략은 무작위)"));
		Ar.Log(TEXT("  MapDebug.List [시드]           슬롯마다 들어간 모듈. 시드를 주면 그 시드의 배치를 미리 봅니다"));
		Ar.Log(TEXT("  MapDebug.Modules [슬롯]        그 슬롯에 넣을 수 있는 모듈 (생략하면 전체)"));
		Ar.Log(TEXT("  MapDebug.Set 슬롯 모듈 [...]   슬롯에 모듈을 넣고 다시 불러옵니다. 모듈 대신 - 는 빈 자리. 여러 쌍 가능"));
		Ar.Log(TEXT("  MapDebug.Unset 슬롯 [...]      직접 넣은 것을 빼고 시드대로 되돌립니다"));
		Ar.Log(TEXT("  MapDebug.Reset                 직접 넣은 것을 모두 뺍니다"));
		Ar.Log(TEXT("  MapDebug.Seed 시드             시드를 바꿔 다시 불러옵니다 (0은 무작위)"));
		Ar.Log(TEXT("  MapDebug.Monsters 0|1          괴물을 끄거나 켜고 다시 불러옵니다"));
		Ar.Log(TEXT("  MapDebug.Battery 0|1           발전기마다 배터리를 미리 넣습니다 (1은 바로 넣고 다시 불러와도 유지, 0은 빼고 다시 불러옴)"));
		Ar.Log(TEXT("  MapDebug.Go 슬롯               그 슬롯 위로 순간이동합니다"));
	}));

	static FAutoConsoleCommandWithWorldArgsAndOutputDevice StartCommand(TEXT("MapDebug.Start"), TEXT("MapDebug.Start [seed]: opens the generated map in the map debug mode"),
		FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
	{
		if (!World || World->GetNetMode() == NM_Client)
		{
			Ar.Log(TEXT("호스트에서만 실행할 수 있습니다"));
			return;
		}
		// 생성 맵 안이면 그 맵을, 아니면(타이틀·로비) 기본 게임 맵을 엽니다. 지금 디버그 모드이면 넣어 둔 모듈도 유지합니다
		const AMapDebugGameMode* Mode = Cast<AMapDebugGameMode>(World->GetAuthGameMode());
		const FString MapPath = AMapGenDirector::Find(World) ? UWorld::RemovePIEPrefix(World->GetOutermost()->GetName()) : GetDefault<UMultiplayerMapSettings>()->GetDefaultMapPackage();
		const int32 Seed = Args.Num() > 0 ? FCString::Atoi(*Args[0]) : 0;
		const FString URL = AMapDebugGameMode::MakeURL(MapPath, Seed, Mode ? Mode->Overrides : TArray<FMapGenSlotOverride>(), Mode && Mode->bNoMonsters, Mode && Mode->bBatteries);
		Ar.Logf(TEXT("맵 디버그 모드로 엽니다: %s"), *URL);
		World->ServerTravel(URL);
	}));

	static FAutoConsoleCommandWithWorldArgsAndOutputDevice ListCommand(TEXT("MapDebug.List"), TEXT("MapDebug.List [seed]: the module in every slot, or a preview of another seed"),
		FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(&List));

	static FAutoConsoleCommandWithWorldArgsAndOutputDevice ModulesCommand(TEXT("MapDebug.Modules"), TEXT("MapDebug.Modules [slot]: the modules that fit a slot"),
		FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(&Modules));

	static FAutoConsoleCommandWithWorldArgsAndOutputDevice SetCommand(TEXT("MapDebug.Set"), TEXT("MapDebug.Set slot module [slot module ...]: forces modules into slots (- leaves it empty) and reloads"),
		FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
	{
		AMapDebugGameMode* Mode = GetMode(World, Ar);
		const AMapGenDirector* Director = AMapGenDirector::Find(World);
		if (!Mode || !Director || !Director->ModuleSet) return;
		if (Args.Num() < 2 || Args.Num() % 2 != 0)
		{
			Ar.Log(TEXT("사용법: MapDebug.Set 슬롯 모듈 [슬롯 모듈 ...]   (모듈 대신 - 는 빈 자리)"));
			return;
		}

		const TArray<AMapGenAnchorSlot*> Slots = GetSlots(World);
		bool bChanged = false;
		for (int32 i = 0; i + 1 < Args.Num(); i += 2)
		{
			const int32 Index = FCString::Atoi(*Args[i]);
			AMapGenAnchorSlot* const* Slot = Slots.FindByPredicate([&](const AMapGenAnchorSlot* Each) { return Each->SlotIndex == Index; });
			if (!Slot)
			{
				Ar.Logf(TEXT("슬롯 %d 이(가) 없습니다"), Index);
				continue;
			}
			const FName ModuleId = Args[i + 1] == TEXT("-") ? NAME_None : FName(*Args[i + 1]);
			if (!ModuleId.IsNone())
			{
				// 대소문자를 틀려도 찾고, 크기가 맞는지 미리 확인합니다
				const FMapGenModuleEntry* Module = Director->ModuleSet->Modules.FindByPredicate([&](const FMapGenModuleEntry& M) { return M.Id == ModuleId; });
				if (!Module)
				{
					Ar.Logf(TEXT("모듈 %s 이(가) 없습니다. MapDebug.Modules %d 로 목록을 보세요"), *Args[i + 1], Index);
					continue;
				}
				if (Module->Size != (*Slot)->SizeGrade)
				{
					Ar.Logf(TEXT("%s 은(는) 크기 %s 라서 %s-%02d 슬롯에 맞지 않습니다"), *Module->Id.ToString(), GradeName(Module->Size), GradeName((*Slot)->SizeGrade), Index);
					continue;
				}
			}
			Mode->Overrides.RemoveAll([&](const FMapGenSlotOverride& O) { return O.SlotIndex == Index; });
			FMapGenSlotOverride& Override = Mode->Overrides.AddDefaulted_GetRef();
			Override.SlotIndex = Index;
			Override.ModuleId = ModuleId;
			Ar.Logf(TEXT("슬롯 %d ← %s"), Index, ModuleId.IsNone() ? TEXT("(빈 자리)") : *ModuleId.ToString());
			bChanged = true;
		}
		if (bChanged) Mode->Reload();
	}));

	static FAutoConsoleCommandWithWorldArgsAndOutputDevice UnsetCommand(TEXT("MapDebug.Unset"), TEXT("MapDebug.Unset slot [slot ...]: gives slots back to the seed and reloads"),
		FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
	{
		AMapDebugGameMode* Mode = GetMode(World, Ar);
		if (!Mode) return;
		int32 Removed = 0;
		for (const FString& Arg : Args)
		{
			const int32 Index = FCString::Atoi(*Arg);
			Removed += Mode->Overrides.RemoveAll([&](const FMapGenSlotOverride& O) { return O.SlotIndex == Index; });
		}
		Ar.Logf(TEXT("직접 넣은 슬롯 %d개를 뺐습니다"), Removed);
		if (Removed > 0) Mode->Reload();
	}));

	static FAutoConsoleCommandWithWorldArgsAndOutputDevice ResetCommand(TEXT("MapDebug.Reset"), TEXT("MapDebug.Reset: removes every forced module and reloads"),
		FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateLambda([](const TArray<FString>&, UWorld* World, FOutputDevice& Ar)
	{
		AMapDebugGameMode* Mode = GetMode(World, Ar);
		if (!Mode) return;
		Mode->Overrides.Reset();
		Mode->Reload();
	}));

	static FAutoConsoleCommandWithWorldArgsAndOutputDevice SeedCommand(TEXT("MapDebug.Seed"), TEXT("MapDebug.Seed seed: reloads with another seed (0 random)"),
		FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
	{
		AMapDebugGameMode* Mode = GetMode(World, Ar);
		if (!Mode) return;
		Mode->DebugSeed = Args.Num() > 0 ? FCString::Atoi(*Args[0]) : 0;
		Mode->Reload();
	}));

	static FAutoConsoleCommandWithWorldArgsAndOutputDevice MonstersCommand(TEXT("MapDebug.Monsters"), TEXT("MapDebug.Monsters 0|1: turns the monsters off or on and reloads"),
		FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
	{
		AMapDebugGameMode* Mode = GetMode(World, Ar);
		if (!Mode) return;
		Mode->bNoMonsters = Args.Num() > 0 && FCString::Atoi(*Args[0]) == 0;
		Mode->Reload();
	}));

	static FAutoConsoleCommandWithWorldArgsAndOutputDevice BatteryCommand(TEXT("MapDebug.Battery"), TEXT("MapDebug.Battery 0|1: puts a battery into every generator now and on every reload (1), or reloads without them (0)"),
		FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
	{
		AMapDebugGameMode* Mode = GetMode(World, Ar);
		if (!Mode) return;
		const bool bOn = Args.Num() == 0 || FCString::Atoi(*Args[0]) != 0;
		if (bOn)
		{
			// 넣는 것은 다시 불러올 필요 없이 바로 합니다. 다음에 다시 불러올 때도 넣도록 기억해 둡니다
			Mode->bBatteries = true;
			Ar.Logf(TEXT("발전기 %d대에 배터리를 넣었습니다. 다시 불러와도 넣은 채로 시작합니다"), Mode->InstallAllBatteries());
		}
		else
		{
			// 이미 넣은 배터리를 빼는 기능은 게임에 없으므로 맵을 다시 불러옵니다
			Mode->bBatteries = false;
			Mode->Reload();
		}
	}));

	static FAutoConsoleCommandWithWorldArgsAndOutputDevice GoCommand(TEXT("MapDebug.Go"), TEXT("MapDebug.Go slot: teleports the host's character above a slot"),
		FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World, FOutputDevice& Ar)
	{
		if (!GetMode(World, Ar) || Args.Num() < 1) return;
		const int32 Index = FCString::Atoi(*Args[0]);
		const AMapGenAnchorSlot* Slot = nullptr;
		for (const AMapGenAnchorSlot* Each : GetSlots(World)) if (Each->SlotIndex == Index) Slot = Each;
		APlayerController* Controller = World->GetFirstPlayerController();
		APawn* Pawn = Controller ? Controller->GetPawn() : nullptr;
		if (!Slot || !Pawn)
		{
			Ar.Logf(TEXT("슬롯 %d 이(가) 없거나 조종하는 캐릭터가 없습니다"), Index);
			return;
		}

		// 슬롯 한가운데는 건물 안일 수 있으므로, 위에서 아래로 쏴서 처음 닿는 바닥 위에 세웁니다
		FVector Where = Slot->GetActorLocation() + FVector(0.0f, 0.0f, 200.0f);
		FHitResult Hit;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(MapDebugGo), false, Pawn);
		if (World->LineTraceSingleByChannel(Hit, Slot->GetActorLocation() + FVector(0.0f, 0.0f, 10000.0f), Slot->GetActorLocation() - FVector(0.0f, 0.0f, 10000.0f), ECC_Visibility, Params))
		{
			Where = Hit.ImpactPoint + FVector(0.0f, 0.0f, 120.0f);
		}
		Pawn->TeleportTo(Where, Pawn->GetActorRotation(), false, true);
		Ar.Logf(TEXT("슬롯 %d 로 이동했습니다"), Index);
	}));
}
