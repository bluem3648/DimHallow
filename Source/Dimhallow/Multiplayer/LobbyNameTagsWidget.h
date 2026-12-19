#pragma once
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "LobbyNameTagsWidget.generated.h"

/**
 *  Lobby only: writes each other player's name above their head, so the team can tell who is who while waiting.
 *  Names fade with distance and hide behind walls. The game map shows no names
 */
UCLASS()
class DIMHALLOW_API ULobbyNameTagsWidget : public UUserWidget
{
	GENERATED_BODY()
protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeTick(const FGeometry& Geometry, float DeltaTime) override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& CullingRect,
		FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const override;

	/** How far above the top of the player's capsule the name sits */
	UPROPERTY(EditDefaultsOnly, Category="Name Tags", meta=(ClampMin="0", Units="cm"))
	float HeightAboveHead = 30.0f;

	/** Names further away than this are not shown */
	UPROPERTY(EditDefaultsOnly, Category="Name Tags", meta=(ClampMin="100", Units="cm"))
	float MaxDistance = 3000.0f;

	/** Names start fading out this much before MaxDistance */
	UPROPERTY(EditDefaultsOnly, Category="Name Tags", meta=(ClampMin="1", Units="cm"))
	float FadeDistance = 800.0f;

	/** Font size of a name */
	UPROPERTY(EditDefaultsOnly, Category="Name Tags", meta=(ClampMin="6", ClampMax="64"))
	int32 FontSize = 18;

private:
	/** A name to draw this frame, where on the widget and how visible */
	struct FTag { FString Name; FVector2D Position; float Opacity = 1.0f; };

	/** Names worked out in NativeTick and drawn in NativePaint */
	TArray<FTag> Tags;
};
