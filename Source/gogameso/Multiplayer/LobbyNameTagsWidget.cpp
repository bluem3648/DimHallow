#include "Multiplayer/LobbyNameTagsWidget.h"
#include "SilentFogStyle.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/Character.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Rendering/DrawElements.h"

TSharedRef<SWidget> ULobbyNameTagsWidget::RebuildWidget()
{
	// 모든 것을 NativePaint에서 그리므로 빈 캔버스 하나만 둡니다. 입력은 받지 않습니다.
	WidgetTree->RootWidget = WidgetTree->ConstructWidget<UCanvasPanel>();
	SetVisibility(ESlateVisibility::HitTestInvisible);
	return Super::RebuildWidget();
}

void ULobbyNameTagsWidget::NativeTick(const FGeometry& Geometry, float DeltaTime)
{
	Super::NativeTick(Geometry, DeltaTime);
	Tags.Reset();

	APlayerController* PC = GetOwningPlayer();
	UWorld* World = GetWorld();
	const AGameStateBase* GameState = World ? World->GetGameState() : nullptr;
	if (!PC || !PC->PlayerCameraManager || !GameState) return;

	const FVector Eye = PC->PlayerCameraManager->GetCameraLocation();
	const APawn* Own = PC->GetPawn();
	for (const APlayerState* Player : GameState->PlayerArray)
	{
		// 내 이름은 띄우지 않습니다.
		const ACharacter* Body = Player ? Cast<ACharacter>(Player->GetPawn()) : nullptr;
		if (!Body || Body == Own || Body->IsHidden()) continue;

		const FVector Head = Body->GetActorLocation()
			+ FVector(0.0f, 0.0f, Body->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + HeightAboveHead);
		const float Distance = static_cast<float>(FVector::Dist(Eye, Head));
		if (Distance > MaxDistance) continue;

		// 벽 너머의 이름은 숨깁니다.
		FCollisionQueryParams Params(SCENE_QUERY_STAT(LobbyNameTag), false, Body);
		if (Own) Params.AddIgnoredActor(Own);
		// 손에 든 아이템처럼 몸에 붙은 것은 가리는 것으로 치지 않습니다.
		TArray<AActor*> Attached;
		Body->GetAttachedActors(Attached, true, true);
		if (Own) Own->GetAttachedActors(Attached, false, true);
		Params.AddIgnoredActors(Attached);
		if (World->LineTraceTestByChannel(Eye, Head, ECC_Visibility, Params)) continue;

		// 화면 픽셀 위치를 이 위젯 크기에 맞춰 옮깁니다. 해상도와 화면 배율이 달라도 머리 위에 맞습니다.
		FVector2D Pixel;
		int32 ViewWidth = 0, ViewHeight = 0;
		PC->GetViewportSize(ViewWidth, ViewHeight);
		if (ViewWidth <= 0 || ViewHeight <= 0 || !PC->ProjectWorldLocationToScreen(Head, Pixel, true)) continue;
		const FVector2D LocalSize = Geometry.GetLocalSize();
		const FVector2D Position(Pixel.X / ViewWidth * LocalSize.X, Pixel.Y / ViewHeight * LocalSize.Y);

		FTag& Tag = Tags.AddDefaulted_GetRef();
		Tag.Name = Player->GetPlayerName();
		Tag.Position = Position;
		Tag.Opacity = FMath::Clamp((MaxDistance - Distance) / FMath::Max(1.0f, FadeDistance), 0.0f, 1.0f);
	}
}

int32 ULobbyNameTagsWidget::NativePaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& CullingRect,
	FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const
{
	const int32 Result = Super::NativePaint(Args, Geometry, CullingRect, Elements, Layer, Style, bEnabled);
	if (Tags.IsEmpty()) return Result;

	const FSlateFontInfo Font = SilentFog::Font(FontSize);
	const TSharedRef<FSlateFontMeasure> Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
	const int32 TextLayer = Result + 1;
	for (const FTag& Tag : Tags)
	{
		const FVector2D Size = Measure->Measure(Tag.Name, Font);
		const FVector2D TopLeft = Tag.Position - FVector2D(Size.X * 0.5, Size.Y);
		// 어두운 로비에서도 읽히도록 살짝 그림자를 깔고 그 위에 씁니다.
		FSlateDrawElement::MakeText(Elements, TextLayer, Geometry.ToPaintGeometry(Size, FSlateLayoutTransform(TopLeft + FVector2D(1.5, 1.5))),
			Tag.Name, Font, ESlateDrawEffect::None, FLinearColor(0.0f, 0.0f, 0.0f, 0.8f * Tag.Opacity));
		FSlateDrawElement::MakeText(Elements, TextLayer + 1, Geometry.ToPaintGeometry(Size, FSlateLayoutTransform(TopLeft)),
			Tag.Name, Font, ESlateDrawEffect::None, SilentFog::Ivory.CopyWithNewOpacity(Tag.Opacity));
	}
	return TextLayer + 1;
}
