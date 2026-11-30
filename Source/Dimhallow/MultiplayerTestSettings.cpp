#include "MultiplayerTestSettings.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Dimhallow.h"

namespace MultiplayerTestSettings
{
	/** A console variable and the value it gets while the lightweight settings are on */
	struct FLightweightSetting
	{
		const TCHAR* Name;
		const TCHAR* Value;
	};

	// local lights and their shadows stay on, so flashlights and lamps still read clearly.
	// monster light perception uses traces, not rendering, so none of this affects it
	static const FLightweightSetting LightweightSettings[] =
	{
		// Lumen keeps its own scene, surface cache and radiance caches per world
		{ TEXT("r.DynamicGlobalIlluminationMethod"), TEXT("0") },
		{ TEXT("r.ReflectionMethod"), TEXT("2") },
		{ TEXT("r.RayTracing.ForceAllRayTracingEffects"), TEXT("0") },

		// virtual shadow maps reserve a large page pool per world. Fall back to small regular shadow maps
		{ TEXT("r.Shadow.Virtual.Enable"), TEXT("0") },
		{ TEXT("r.Shadow.MaxResolution"), TEXT("1024") },
		{ TEXT("r.Shadow.MaxCSMResolution"), TEXT("1024") },

		// the global distance field is only needed by the features turned off here
		{ TEXT("r.DistanceFieldAO"), TEXT("0") },
		{ TEXT("r.DistanceFieldShadowing"), TEXT("0") },
		{ TEXT("r.AOGlobalDistanceField"), TEXT("0") },

		// volumetric fog volumes and their history
		{ TEXT("r.VolumetricFog"), TEXT("0") },

		// render fewer pixels, and use TAA since TSR keeps several full resolution history buffers
		{ TEXT("r.ScreenPercentage"), TEXT("67") },
		{ TEXT("r.AntiAliasingMethod"), TEXT("2") },

		// cap streamed texture memory, in MB
		{ TEXT("r.Streaming.PoolSize"), TEXT("512") },
	};

	/** Values to put back when the settings are turned off, by console variable name */
	static TMap<FString, FString> SavedValues;

	/** If true, the lightweight settings are applied */
	static bool bEnabled = false;

	/** If true, a multiplayer Play In Editor session turned the settings on and should turn them back off */
	static bool bEnabledBySession = false;

	void SetLightweightRendering(bool bEnable)
	{
		if (bEnable == bEnabled)
		{
			return;
		}

		bEnabled = bEnable;

		if (bEnable)
		{
			SavedValues.Reset();

			for (const FLightweightSetting& Setting : LightweightSettings)
			{
				if (IConsoleVariable* CVar = IConsoleManager::Get().FindConsoleVariable(Setting.Name))
				{
					SavedValues.Add(Setting.Name, CVar->GetString());

					// keep the variable's priority so later scalability or settings changes still take effect
					CVar->SetWithCurrentPriority(Setting.Value);
				}
			}
		}
		else
		{
			for (const TPair<FString, FString>& Saved : SavedValues)
			{
				if (IConsoleVariable* CVar = IConsoleManager::Get().FindConsoleVariable(*Saved.Key))
				{
					CVar->SetWithCurrentPriority(*Saved.Value);
				}
			}

			SavedValues.Reset();
		}

		UE_LOG(LogDimhallow, Display, TEXT("Lightweight rendering for multiplayer testing: %s"), bEnable ? TEXT("ON") : TEXT("OFF"));
	}

	bool IsLightweightRenderingEnabled()
	{
		return bEnabled;
	}

#if !UE_BUILD_SHIPPING
	static FAutoConsoleCommand LightweightRenderingCommand(
		TEXT("Dimhallow.LightweightRendering"),
		TEXT("Turns the lightweight rendering settings for multiplayer testing on (1) or off (0). With no argument, toggles them."),
		FConsoleCommandWithArgsDelegate::CreateLambda([](const TArray<FString>& Args)
		{
			const bool bEnable = Args.Num() > 0 ? FCString::Atoi(*Args[0]) != 0 : !bEnabled;

			// a manual choice sticks until changed by hand
			bEnabledBySession = false;

			SetLightweightRendering(bEnable);
		}));
#endif
}

bool UMultiplayerTestSettingsSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::PIE;
}

void UMultiplayerTestSettingsSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);

	// each player in a single process session has its own world, and they start one after another
	int32 NumPlayWorlds = 0;

	for (const FWorldContext& Context : GEngine->GetWorldContexts())
	{
		if (Context.WorldType == EWorldType::PIE && Context.World())
		{
			++NumPlayWorlds;
		}
	}

	if (NumPlayWorlds >= 2 && !MultiplayerTestSettings::IsLightweightRenderingEnabled())
	{
		MultiplayerTestSettings::bEnabledBySession = true;
		MultiplayerTestSettings::SetLightweightRendering(true);
	}
}

void UMultiplayerTestSettingsSubsystem::Deinitialize()
{
	// the session is ending. Leave the settings alone if they were turned on by hand
	if (MultiplayerTestSettings::bEnabledBySession)
	{
		MultiplayerTestSettings::bEnabledBySession = false;
		MultiplayerTestSettings::SetLightweightRendering(false);
	}

	Super::Deinitialize();
}
