// Copyright Epic Games, Inc. All Rights Reserved.

#include "gogameso.h"
#include "Modules/ModuleManager.h"
#include "Misc/CoreDelegates.h"
#include "Misc/ConfigCacheIni.h"
#include "Containers/Ticker.h"
#include "Framework/Application/SlateApplication.h"
#include "Framework/Docking/TabManager.h"
#include "Widgets/SWindow.h"

/** The game module. In the editor it can also open the main window full screen, for whoever turns that on for themselves */
class FgogamesoModule : public FDefaultGameModuleImpl
{
public:

	virtual void StartupModule() override
	{
#if WITH_EDITOR
		// opt in per person, in Saved/Config/WindowsEditor/EditorPerProjectUserSettings.ini:
		// [gogameso.Editor]
		// bStartFullscreen=True
		if (!GIsEditor || IsRunningCommandlet() || FApp::IsUnattended())
		{
			return;
		}

		FCoreDelegates::OnPostEngineInit.AddLambda([]()
		{
			bool bFullscreen = false;
			GConfig->GetBool(TEXT("gogameso.Editor"), TEXT("bStartFullscreen"), bFullscreen, GEditorPerProjectIni);

			if (!bFullscreen)
			{
				return;
			}

			// the main window shows up a little after the engine is up, so keep looking for it
			FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([](float)
			{
				const TSharedPtr<SWindow> Root = FSlateApplication::IsInitialized() ? FGlobalTabmanager::Get()->GetRootWindow() : nullptr;

				if (!Root.IsValid())
				{
					return true;
				}

				Root->SetWindowMode(EWindowMode::WindowedFullscreen);
				return false;
			}), 0.5f);
		});
#endif
	}
};

IMPLEMENT_PRIMARY_GAME_MODULE( FgogamesoModule, gogameso, "gogameso" );

DEFINE_LOG_CATEGORY(Loggogameso)
