#pragma once
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Styling/SlateBrush.h"
#include "GeneratorRepairWidget.generated.h"

/**
 *  Objective and interaction HUD, drawn in the settings and lobby ink (dark panels, corner marks, Korean titles with English captions).
 *  Generator repair and medkit revive show as a thin ring around the crosshair, with the skill check as an arc and a sweeping needle.
 *  Being downed and the exit objective show in a small panel at the bottom. Escaping shows a card in the middle with the team's state,
 *  which shrinks to a band at the top while spectating. When the round ends only its heading shows while the screen fades out.
 *  Judging is on the server; this widget only presents the replicated state
 */
UCLASS()
class DIMHALLOW_API UGeneratorRepairWidget : public UUserWidget
{
	GENERATED_BODY()
protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeTick(const FGeometry& Geometry, float DeltaTime) override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& CullingRect,
		FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const override;

	/** Radius of the ring around the crosshair */
	UPROPERTY(EditDefaultsOnly, Category="Generator UI", meta=(ClampMin="10"))
	float RingRadius = 64.0f;

	/** Width of the skill check's good arc. The ring and the needle scale with it */
	UPROPERTY(EditDefaultsOnly, Category="Generator UI", meta=(ClampMin="2"))
	float CheckArcWidth = 13.0f;

	/** Colour of the skill check's good arc. Kept cool so it stands out against the generator's orange lamps */
	UPROPERTY(EditDefaultsOnly, Category="Generator UI")
	FLinearColor CheckColor = FLinearColor::FromSRGBColor(FColor(63, 224, 208));

	/** Colour of the good arc while the needle is inside it */
	UPROPERTY(EditDefaultsOnly, Category="Generator UI")
	FLinearColor CheckHotColor = FLinearColor::FromSRGBColor(FColor(159, 255, 245));

	/** Colour of the bonus end of the good arc */
	UPROPERTY(EditDefaultsOnly, Category="Generator UI")
	FLinearColor CheckGreatColor = FLinearColor::White;


private:
	/** What is on screen this frame */
	enum class EView : uint8 { None, Ring, Panel, EscapeCard, EscapeBand, RoundEnd };
	/** A key and what it does, such as "E" and "수리 시작" */
	struct FKeyHint { FString Key; FString Text; };

	EView View = EView::None;
	/** Ring: title beside the value ("발전기" "35%"), its colour, progress, and the skill check */
	FString RingTitle;
	FString RingValue;
	FLinearColor RingColor = FLinearColor::White;
	FLinearColor RingTitleColor = FLinearColor::White;
	float RingProgress = 0.0f;
	bool bCheck = false;
	float CheckPhase = 0.0f;
	float GoodStart = 0.0f;
	float GoodWidth = 0.0f;
	float GreatWidth = 0.0f;
	/** Panel and cards: heading with its English caption, the line under it, and an optional progress (negative hides it) */
	FString Heading;
	FString Caption;
	FString Line;
	FLinearColor LineColor = FLinearColor::White;
	float PanelProgress = -1.0f;
	TArray<FKeyHint> Keys;
	/** Escape card: each player's state in join order: 0 still out there, 1 escaped, 2 downed */
	TArray<uint8> Team;
	/** Spectating: whether the band at the top shows too. Only for a dead player; escaping is shown by the results screen */
	bool bBandPanel = false;
	/** Number of the teammate being spectated, or 0 */
	int32 SpectatedNumber = 0;
	/** World time this computer first saw its player escaped, or negative */
	double EscapedSeenTime = -1.0;

	/** Panel background, kept for the renderer */
	FSlateBrush PanelBrush;
};
