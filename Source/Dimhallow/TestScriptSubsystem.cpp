#include "TestScriptSubsystem.h"
#include "Dimhallow.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"

void UTestScriptSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
#if !UE_BUILD_SHIPPING
	FString Script;
	if (!FParse::Value(FCommandLine::Get(), TEXT("DimTestScript="), Script, false)) return;
	Script.ParseIntoArray(Steps, TEXT(";"));
	for (FString& Step : Steps) Step.TrimStartAndEndInline();
	UE_LOG(LogDimhallow, Log, TEXT("[TestScript] %d steps"), Steps.Num());
	TickHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &UTestScriptSubsystem::Tick), 0.25f);
#endif
}

void UTestScriptSubsystem::Deinitialize()
{
	FTSTicker::GetCoreTicker().RemoveTicker(TickHandle);
	Super::Deinitialize();
}

bool UTestScriptSubsystem::Tick(float DeltaTime)
{
	UWorld* World = GetGameInstance()->GetWorld();
	APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
	if (!WaitMap.IsEmpty())
	{
		// 타이틀처럼 캐릭터가 없는 맵도 있어서, 컨트롤러만 있으면 도착한 것으로 봅니다(뒤에 3초 더 기다림)
		if (!PC || !UGameplayStatics::GetCurrentLevelName(World).Contains(WaitMap)) return true;
		UE_LOG(LogDimhallow, Log, TEXT("[TestScript] Reached %s"), *WaitMap);
		WaitMap.Reset();
		WaitUntil = FPlatformTime::Seconds() + 3.0;
	}
	// 창이 뒤에 있으면 프레임이 느려지므로 실제 시계로 기다립니다
	while (FPlatformTime::Seconds() >= WaitUntil && Steps.Num() > 0)
	{
		const FString Step = Steps[0];
		Steps.RemoveAt(0);
		if (Step.StartsWith(TEXT("wait ")) && !Step.StartsWith(TEXT("waitmap "))) { WaitUntil = FPlatformTime::Seconds() + FCString::Atod(*Step.Mid(5)); continue; }
		if (Step.StartsWith(TEXT("waitmap "))) { WaitMap = Step.Mid(8); return true; }
		if (Step == TEXT("quit")) { FPlatformMisc::RequestExit(false); return false; }
		UE_LOG(LogDimhallow, Log, TEXT("[TestScript] > %s"), *Step);
		if (PC) PC->ConsoleCommand(Step);
		WaitUntil = FPlatformTime::Seconds() + 0.5;
	}
	return Steps.Num() > 0 || !WaitMap.IsEmpty();
}
