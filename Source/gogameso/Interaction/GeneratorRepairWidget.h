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
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Generator UI") FLinearColor GoodColor = FLinearColor(0.1f, 0.65f, 0.3f);
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Generator UI") FLinearColor GreatColor = FLinearColor(1.0f, 0.7f, 0.1f);
	UPROPERTY(Transient) TObjectPtr<class UTextBlock> Title;
	UPROPERTY(Transient) TObjectPtr<class UTextBlock> Hint;
	UPROPERTY(Transient) TObjectPtr<class UProgressBar> Progress;
	UPROPERTY(Transient) TObjectPtr<class UCanvasPanel> SkillCanvas;
	UPROPERTY(Transient) TObjectPtr<class UImage> GoodZone;
	UPROPERTY(Transient) TObjectPtr<class UImage> GreatZone;
	UPROPERTY(Transient) TObjectPtr<class UImage> Needle;
};
