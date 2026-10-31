#pragma once

#include "CoreMinimal.h"
#include "Fonts/CompositeFont.h"
#include "Styling/SlateTypes.h"
#include "Misc/Paths.h"
#include "Blueprint/WidgetTree.h"
#include "Components/TextBlock.h"

/** Shared packaged typefaces and ink colors for the Silent Fog UI. */
namespace SilentFog
{
	inline const FLinearColor Ivory(0.86f, 0.85f, 0.78f);
	inline const FLinearColor Muted(0.58f, 0.61f, 0.58f);
	inline const FLinearColor Line(0.72f, 0.73f, 0.66f, 0.32f);

	/** Korean and Latin serif text, loaded from the staged UI font directory. */
	inline FSlateFontInfo Font(int32 Size)
	{
		static TSharedPtr<const FCompositeFont> Typeface = MakeShared<FCompositeFont>(FName(TEXT("Regular")),
			FPaths::ProjectContentDir() / TEXT("UI/Fonts/NanumMyeongjo-Regular.ttf"), EFontHinting::Default, EFontLoadingPolicy::LazyLoad);
		return FSlateFontInfo(Typeface, Size);
	}

	/** Preserve designer sizes while giving blueprint labels the same typeface. */
	inline void ApplyTypography(UWidgetTree* Tree)
	{
		if (!Tree) return;
		Tree->ForEachWidget([](UWidget* Widget)
		{
			if (auto* Text = Cast<UTextBlock>(Widget))
			{
				Text->SetFont(Font(Text->GetFont().Size));
				Text->SetColorAndOpacity(Ivory);
				Text->SetShadowColorAndOpacity(FLinearColor(0, 0, 0, 0.85f));
				Text->SetShadowOffset(FVector2D(1, 1));
			}
		});
	}
}
