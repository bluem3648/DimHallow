#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "ShellDropWidget.generated.h"

class UTextBlock;

/**
 *  Small panel at the bottom center while G is held to drop a chosen number of shells,
 *  such as "버릴 탄: 3발 / 보유 12발"
 */
UCLASS()
class DIMHALLOW_API UShellDropWidget : public UUserWidget
{
	GENERATED_BODY()

public:

	/** Shows how many shells will be dropped out of how many are held */
	void SetCounts(int32 ToDrop, int32 Held);

protected:

	/** Builds the panel in code */
	virtual TSharedRef<SWidget> RebuildWidget() override;

	/** Count line */
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> CountText;

	/** Last numbers shown, to avoid setting the same text every frame */
	int32 LastDrop = -1;
	int32 LastHeld = -1;
};
