#pragma once
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "GeneratorRepairWidget.generated.h"

// UMG 위젯 BP의 부모로도 사용할 수 있습니다. 판정은 서버, 이 위젯은 표시만 담당합니다.
UCLASS()
class GOGAMESO_API UGeneratorRepairWidget : public UUserWidget
{
	GENERATED_BODY()
protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeTick(const FGeometry& Geometry, float DeltaTime) override;
	/** Draws the horizontal check using the same normalized phase as the server. */
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& CullingRect,
		FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const override;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Generator UI") FLinearColor GoodColor = FLinearColor(0.18f, 0.43f, 0.48f, 0.8f);
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Generator UI") FLinearColor GreatColor = FLinearColor(0.31f, 0.78f, 0.88f);
	/** Frame around the active objective or interaction. */
	UPROPERTY(Transient) TObjectPtr<class UBorder> Panel;
	/** Small section label above the title. */
	UPROPERTY(Transient) TObjectPtr<class UTextBlock> Section;
	UPROPERTY(Transient) TObjectPtr<class UTextBlock> Title;
	UPROPERTY(Transient) TObjectPtr<class UTextBlock> Hint;
	UPROPERTY(Transient) TObjectPtr<class UProgressBar> Progress;
	UPROPERTY(Transient) TObjectPtr<class UCanvasPanel> SkillCanvas;
	/** Collapses the entire check, including its reserved space, when inactive. */
	UPROPERTY(Transient) TObjectPtr<class USizeBox> SkillSize;
	/** Current replicated check projected onto the timing track. Presentation only. */
	float CheckPhase = 0.f;
	float GoodStart = 0.f;
	float GoodWidth = 0.f;
	float GreatWidth = 0.f;
	bool bDrawCheck = false;
};
